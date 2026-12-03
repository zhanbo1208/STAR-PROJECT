"""Compile and run the opt-in experiments. Windows uses an x64 VS developer prompt."""
import argparse
import csv
import hashlib
import json
import platform
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import sys

from archive_validation import verify_archive

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
VALIDATION = HERE.parent
SOURCE = ROOT / "Source" / "StarProject"


def compare_reference(revision, output):
    """Run the same probes against a Git-object snapshot of the parent kernel."""
    commit = subprocess.check_output(
        ["git", "rev-parse", "--verify", revision + "^{commit}"], cwd=ROOT, text=True).strip()
    paths = {
        "Source/StarProject": ["SurveyWeather.cpp", "SurveyWeather.h", "SurveyAtmosphereModel.cpp",
                               "SurveyAtmosphereModel.h", "SurveyEnvironmentClock.h"],
        "Playtests/MissionGuidance/Source/StarProject": ["SurveyWeatherKernel.inl", "SurveyWeatherTypes.inl",
                                                        "SurveyEnvironmentClock.h"],
        "Tools/WeatherValidation/Standalone": ["CoreTypes.h", "CoreMinimal.h"],
    }
    with tempfile.TemporaryDirectory() as reference_tree:
        tree = Path(reference_tree)
        for folder, names in paths.items():
            (tree / folder).mkdir(parents=True, exist_ok=True)
            for filename in names:
                path = folder + "/" + filename
                (tree / path).write_bytes(subprocess.check_output(["git", "show", commit + ":" + path], cwd=ROOT))
        mirror = tree / HERE.relative_to(ROOT)
        shutil.copytree(HERE, mirror, ignore=shutil.ignore_patterns("__pycache__"))
        out = tree / "results"
        subprocess.run([sys.executable, mirror / "run.py", out], check=True)
        records = []
        for filename in ["verification.csv", "global.csv", "regional.csv", "regional_summary.csv", "background.csv"]:
            def read_records(directory):
                with (directory / filename).open(newline="") as handle:
                    return [{k: v for k, v in row.items() if not k.endswith("_us")}
                            for row in csv.DictReader(handle)]
            old, new = read_records(out), read_records(output)
            if old != new:
                raise ValueError("Reference mismatch in " + filename)
            records.append((commit, filename, len(new), "identical"))
        if json.loads((out / "archive.json").read_text()) != json.loads((output / "archive.json").read_text()):
            raise ValueError("Reference mismatch in archive restart verification")
        with (output / "parity.csv").open("w", newline="") as handle:
            writer = csv.writer(handle)
            writer.writerow(["reference_revision", "table", "rows", "nontiming_fields"])
            writer.writerows(records)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="directory for new CSV results")
    parser.add_argument("--compare-ref", help="verify the same traces against the Phase I Git revision")
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(exist_ok=True, parents=True)
    compiler = os.environ.get("CXX") or shutil.which("c++") or shutil.which("cl")
    if not compiler:
        parser.error("Set CXX to a C++20 compiler, or activate the x64 VS developer prompt.")
    msvc = Path(compiler).stem.lower() in {"cl", "clang-cl"}
    with tempfile.TemporaryDirectory() as work_dir:
        work = Path(work_dir)
        def build(name, sources):
            executable = work / (name + (".exe" if os.name == "nt" else ""))
            includes = [VALIDATION / "Standalone", SOURCE]
            if msvc:
                flags = ["/nologo", "/EHsc", "/std:c++20", "/O2", "/utf-8",
                         *["/I" + str(p) for p in includes], "/Fe:" + str(executable)]
            else:
                flags = ["-std=c++20", "-O2", *["-I" + str(p) for p in includes], "-o", str(executable)]
            subprocess.run([compiler, *flags, *map(str, sources)], cwd=work, check=True)
            return executable
        verify = build("verify", [HERE / "Verification.cpp"])
        checks = subprocess.run([verify], capture_output=True, check=True)
        (output / "verification.csv").write_bytes(checks.stdout)
        globe = build("globe", [HERE / "Globe.cpp", SOURCE / "SurveyWeather.cpp",
                               SOURCE / "SurveyAtmosphereModel.cpp"])
        subprocess.run([globe, output], cwd=work, check=True)
        archive = build("archive", [HERE / "ArchiveReplay.cpp", SOURCE / "SurveyWeather.cpp",
                                  SOURCE / "SurveyAtmosphereModel.cpp"])
        archive_results = verify_archive(archive, work)
        (output / "archive.json").write_text(json.dumps(archive_results, indent=2) + "\n", encoding="utf-8")
        version = subprocess.run([compiler] if msvc else [compiler, "--version"],
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 text=True, errors="replace", cwd=work)
        banner = next((line.strip() for line in version.stdout.splitlines() if line.strip()), "")
        provenance = {"os": platform.system(), "machine": platform.machine(),
                      "python": platform.python_version(), "compiler": banner,
                      "build_flags": ["/std:c++20", "/O2", "/EHsc", "/utf-8"] if msvc else ["-std=c++20", "-O2"],
                      "executable_sha256": {p.stem: hashlib.sha256(p.read_bytes()).hexdigest()
                                            for p in (verify, globe, archive)}}
        (output / "build.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf-8")
    if args.compare_ref:
        compare_reference(args.compare_ref, output)


if __name__ == "__main__":
    main()

