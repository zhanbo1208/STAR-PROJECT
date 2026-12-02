"""Build the root Windows Development candidate and verify its packaged suite and six restart processes."""
import argparse
from datetime import datetime
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import time
from uuid import uuid4


ROOT = Path(__file__).resolve().parents[2]
RESTART_CASES = {(site, phase) for site in ("Port", "Field", "Orbit") for phase in ("Write", "Read")}


def expected_tests():
    names = set()
    pattern = re.compile(r'IMPLEMENT_\w+_AUTOMATION_TEST\s*\(\s*\w+\s*,\s*"([^"]+)"')
    for source in (ROOT / "Source/StarProject/Tests").glob("*.cpp"):
        names.update(pattern.findall(source.read_text(encoding="utf-8-sig")))
    if not {"StarProject.Atmosphere.EnvironmentRuntime", "StarProject.Journal.EnvironmentCompatibility"} <= names:
        raise RuntimeError("new environment tests missing from checkout")
    return names


def check_suite(report_dir):
    report = json.loads((report_dir / "index.json").read_text(encoding="utf-8-sig"))
    results = [case for case in report["tests"] if case["fullTestPath"].startswith("StarProject.")]
    missing = sorted(expected_tests() - {case["fullTestPath"] for case in results})
    failed = {case["fullTestPath"]: case["state"] for case in results
              if case["state"] != "Success" or case.get("errors", 0)}
    if missing or failed or report.get("failed", 0):
        raise RuntimeError(f"Missing tests {missing}. Unsuccessful tests {failed}. See {report_dir}.")
    return {"passed": len(results), "warnings": sum(test.get("warnings", 0) for test in results)}


def check_restarts(log_dir, run_id):
    evidence = {}
    for site, phase in sorted(RESTART_CASES):
        log = log_dir / f"Restart-{run_id}-{site}-{phase}.log"
        data = log.read_bytes()
        encoding = "utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig"
        log_text = data.decode(encoding, errors="replace")
        # An unphased ProcessRestart returns Success during the ordinary suite.
        # Only the selected branch emits this marker after its journal checks.
        marker = f"SurveyRestartExercised Site={site} Phase={phase} Profile={run_id}{site}"
        markers = re.findall(r"LogTemp: Display: (SurveyRestartExercised [^\r\n]+)", log_text)
        if markers != [marker]:
            raise RuntimeError(f"Expected one matching journal phase marker in {log}")
        results = re.findall(r"Result=\{([^}]+)\} Name=\{ProcessRestart\}", log_text)
        if results != ["Success"]:
            raise RuntimeError(f"Unexpected ProcessRestart results {results} in {log}")
        evidence[f"{site}-{phase}"] = log.name
    return {"processes_passed": len(evidence), "logs": evidence}


def run_logged(command, log_path, minutes):
    print(f"Running {log_path.stem}. Log: {log_path}", flush=True)
    begin = time.monotonic()
    with log_path.open("wb") as log:
        proc = subprocess.Popen(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
        try:
            code = proc.wait(timeout=minutes * 60)
        except (subprocess.TimeoutExpired, KeyboardInterrupt):
            subprocess.run(["taskkill.exe", "/T", "/F", "/PID", str(proc.pid)], check=False)
            raise
    if code:
        raise RuntimeError(f"Process exited {code}. See {log_path}.")
    return round(time.monotonic() - begin, 2)


def build_candidate(engine, powershell, dest, summary):
    version = json.loads((engine / "Engine/Build/Build.version").read_text(encoding="utf-8-sig"))
    summary["engine"] = version
    if [version[k] for k in ("MajorVersion", "MinorVersion", "PatchVersion")] != [5, 8, 4]:
        raise RuntimeError("The root project requires UE 5.8.4 (reference changelist 58902052)")
    for file in (ROOT / "Content").rglob("*"):
        if file.suffix.lower() in {".umap", ".uasset"}:
            with file.open("rb") as stream:
                if stream.read(42).startswith(b"version https://git-lfs.github.com/spec/"):
                    raise RuntimeError(f"Unhydrated package input {file}. Run git lfs pull --include=\"Content/**\".")
    summary["editor_build_seconds"] = run_logged(
        [*powershell, ROOT / "BuildEditor.ps1", "-EngineRoot", engine], dest / "editor-build.log", 120)
    archive = dest / "Archive"
    summary["package_seconds"] = run_logged([*powershell, ROOT / "PackageWindows.ps1", "-EngineRoot", engine,
                                             "-ArchiveDirectory", archive], dest / "package.log", 300)
    return archive / "Windows/StarProject.exe"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    candidate = parser.add_mutually_exclusive_group(required=True)
    candidate.add_argument("--engine", type=Path, help="Build using this UE 5.8.4 installation")
    candidate.add_argument("--game", type=Path, help="Reuse this root Windows Development StarProject.exe")
    parser.add_argument("--output", type=Path, default=ROOT / "Build/AtmosphereAcceptance",
                        help="Parent directory for a new run with logs and JSON")
    parser.add_argument("--suite-minutes", type=int, default=60, choices=range(1, 721), metavar="1..720")
    args = parser.parse_args()
    if os.name != "nt":
        parser.error("Requires Windows, the root Development package and a graphics-capable session.")
    run_id = uuid4().hex[:12]
    dest = args.output.resolve() / f"{datetime.now():%Y%m%d-%H%M%S}-{run_id}"
    dest.mkdir(parents=True)
    summary = {"checkout": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
               "status": subprocess.check_output(["git", "status", "--porcelain"], cwd=ROOT, text=True),
               "platform": platform.platform(), "mode": "existing-package" if args.game else "build-from-checkout",
               "result": "incomplete", "failures": {}}
    ps = [str(Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"),
          "-NoProfile", "-NonInteractive", "-File"]
    try:
        game = args.game.resolve() if args.game else build_candidate(args.engine.resolve(), ps, dest, summary)
        if not game.is_file():
            raise FileNotFoundError(game)
        summary["game"] = str(game)
        binary = game.parent / "StarProject/Binaries/Win64/StarProject.exe"
        if not binary.is_file():
            raise FileNotFoundError(f"Launch the packaged Windows/StarProject.exe. Missing runtime binary {binary}")
        with binary.open("rb") as stream:
            digest = hashlib.sha256()
            for piece in iter(lambda: stream.read(1 << 20), b""):
                digest.update(piece)
        summary["runtime_exe_sha256"] = digest.hexdigest()
        report = dest / "suite-report"
        # UE reads the raw Win32 command line. Keep quoted values after '=' so
        # FParse reads command strings and paths containing spaces correctly.
        command = (f'"{game}" -unattended -nosound -windowed -RenderOffscreen '
                   f'-SurveyTestProfile={run_id} -ExecCmds="Automation RunTests StarProject." '
                   f'-TestExit="Automation Test Queue Empty" -ReportExportPath="{report}" '
                   f'-abslog="{dest / "suite.log"}"')
        try:
            summary["suite_seconds"] = run_logged(command, dest / "suite-process.log", args.suite_minutes)
            summary["suite"] = check_suite(report)
        except Exception as exc:
            summary["failures"]["suite"] = str(exc)
        restart = dest / "restart"
        try:
            summary["restart_seconds"] = run_logged([*ps, ROOT / "Tools/TestCheckpointRestart.ps1", "-Game", game,
                                                      "-LogDirectory", restart, "-RunId", run_id],
                                                     dest / "restart-process.log", 12)
            summary["restart"] = check_restarts(restart, run_id)
        except Exception as exc:
            summary["failures"]["restart"] = str(exc)
        summary["result"] = "failed" if summary["failures"] else "passed"
    except Exception as exc:
        summary["failures"]["preparation"] = str(exc)
        summary["result"] = "failed"
    finally:
        (dest / "acceptance.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
        print(f'{summary["result"]}. Evidence: {dest}')
        for stage, reason in summary["failures"].items():
            print(f"{stage}: {reason}", file=sys.stderr)
    return int(summary["result"] != "passed")


if __name__ == "__main__":
    sys.exit(main())
