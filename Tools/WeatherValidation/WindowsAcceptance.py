"""Build the root Windows Development candidate and verify its suite, express route and journal restarts."""
import argparse
import csv
from datetime import datetime
import hashlib
import json
import math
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
EXPRESS_TEST = "StarProject.Settlement.ExpressToExchange"


def expected_tests():
    names = set()
    pattern = re.compile(r'IMPLEMENT_\w+_AUTOMATION_TEST\s*\(\s*\w+\s*,\s*"([^"]+)"')
    for source in (ROOT / "Source/StarProject/Tests").glob("*.cpp"):
        names.update(pattern.findall(source.read_text(encoding="utf-8-sig")))
    if not {"StarProject.Atmosphere.EnvironmentRuntime", "StarProject.Journal.EnvironmentCompatibility"} <= names:
        raise RuntimeError("new environment tests missing from checkout")
    return names


def check_suite(report_dir, required_tests):
    report = json.loads((report_dir / "index.json").read_text(encoding="utf-8-sig"))
    results = [case for case in report["tests"] if case["fullTestPath"].startswith("StarProject.")]
    missing = sorted(required_tests - {case["fullTestPath"] for case in results})
    failed = {case["fullTestPath"]: case["state"] for case in results
              if case["state"] != "Success" or case.get("errors", 0)}
    if missing or failed or report.get("failed", 0):
        raise RuntimeError(f"Missing tests {missing}. Unsuccessful tests {failed}. See {report_dir}.")
    return {"passed": len(results), "warnings": sum(test.get("warnings", 0) for test in results)}


def check_express_route(csv_path):
    required = ["01-Ride", "07-LiftMenu", "08-LiftArrival", "GlassBridge", "14-Dispatch", "15-Journal"]
    visited = []
    samples = 0
    first_frame = None
    previous_frame, previous_time = -1, -1.
    with csv_path.open(encoding="utf-8-sig", newline="") as csv_file:
        for row in csv.DictReader(csv_file):
            seconds, frame = float(row["time"]), int(row["frame"])
            if not math.isfinite(seconds) or seconds < 0. or seconds < previous_time or frame < 0 or frame < previous_frame:
                raise RuntimeError(f"Invalid express route time or frame at sample {samples + 1}")
            if first_frame is None:
                first_frame = frame
            previous_time, previous_frame = seconds, frame
            samples += 1
            section = row["section"]
            if section in required and (not visited or section != visited[-1]):
                visited.append(section)
    if visited != required or previous_time <= 0. or first_frame == previous_frame:
        raise RuntimeError(f"Incomplete express journey in {csv_path}: {visited}")
    return {"samples": samples, "duration_seconds": previous_time, "milestones": visited}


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


def run_game_tests(game, dest, label, test_filter, profile, minutes, extra_options=""):
    report = dest / f"{label}-report"
    # UE reparses the raw Win32 command line; quote values containing spaces after '='.
    command = (f'"{game}" -unattended -nosound -windowed -RenderOffscreen '
               f'-SurveyTestProfile={profile} -ExecCmds="Automation RunTests {test_filter}" '
               f'-TestExit="Automation Test Queue Empty" -ReportExportPath="{report}" '
               f'-abslog="{dest / (label + ".log")}" {extra_options}')
    return run_logged(command, dest / f"{label}-process.log", minutes)


def package_inputs(root):
    # Read the tracked inventory too: walking existing files alone silently skips a missing map.
    tracked = subprocess.check_output(["git", "ls-files", "-z", "--", "Content"], cwd=root)
    assets = {root / os.fsdecode(name) for name in tracked.split(b"\0") if name}
    assets.update((root / "Content").rglob("*"))
    assets = sorted(p for p in assets if p.suffix.lower() in {".umap", ".uasset"})
    absent, pointers = [], []
    for path in assets:
        name = path.relative_to(root).as_posix()
        if not path.is_file():
            absent.append(name)
            continue
        with path.open("rb") as stream:
            if stream.read(42).startswith(b"version https://git-lfs.github.com/spec/"):
                pointers.append(name)
    return {"assets": len(assets), "missing": absent, "lfs_pointers": pointers}


def build_candidate(engine, powershell, dest, summary):
    version = json.loads((engine / "Engine/Build/Build.version").read_text(encoding="utf-8-sig"))
    summary["engine"] = version
    if [version[k] for k in ("MajorVersion", "MinorVersion", "PatchVersion")] != [5, 8, 4]:
        raise RuntimeError("The root project requires UE 5.8.4 (reference changelist 58902052)")
    inputs = package_inputs(ROOT)
    summary["package_inputs"] = inputs
    if inputs["missing"] or inputs["lfs_pointers"] or not inputs["assets"]:
        raise RuntimeError(f"Cannot cook {inputs['assets']} package inputs: {len(inputs['missing'])} missing files, "
                           f"{len(inputs['lfs_pointers'])} Git LFS pointers. See package_inputs in acceptance.json.")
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
    summary = {"platform": platform.platform(), "mode": "existing-package" if args.game else "build-from-checkout",
               "result": "incomplete", "failures": {}}
    for field, git_args in (("checkout", ["rev-parse", "HEAD"]), ("status", ["status", "--porcelain"])):
        try:
            result = subprocess.run(["git", *git_args], cwd=ROOT, text=True, errors="replace",
                                    capture_output=True, check=True)
            summary[field] = result.stdout.rstrip() if field == "checkout" else result.stdout
        except (OSError, subprocess.CalledProcessError) as exc:
            summary[field] = None
            summary["failures"][f"git_{field}"] = getattr(exc, "stderr", None) or str(exc)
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
        try:
            summary["suite_seconds"] = run_game_tests(game, dest, "suite", "StarProject.", run_id, args.suite_minutes)
            summary["suite"] = check_suite(dest / "suite-report", expected_tests())
        except Exception as exc:
            summary["failures"]["suite"] = str(exc)
        try:
            route = dest / "express-route"
            summary["express_seconds"] = run_game_tests(game, dest, "express", EXPRESS_TEST, run_id + "Express",
                                                        20, f'-RouteAudit="{route}" -SurfaceMetricsOnly')
            summary["express"] = check_suite(dest / "express-report", {EXPRESS_TEST})
            summary["express"].update(check_express_route(route / "frametimes.csv"))
        except Exception as exc:
            summary["failures"]["express"] = str(exc)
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
