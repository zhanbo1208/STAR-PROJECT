"""Audit stiff soil-air exchange and fresh-process replay using the compiled game weather kernel."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def compile_probe(root, dest):
    sources = root / "Source" / "StarProject"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2",
                    "-I", root/"Tools/WeatherValidation/Standalone", "-I", sources,
                    HERE/"ThinAirStress.cpp", sources/"SurveyWeather.cpp",
                    sources/"SurveyAtmosphereModel.cpp", "-o", dest], check=True)


def capture(binary, *args, check=True):
    return subprocess.run([binary, *args], check=check, capture_output=True,
                          text=True, timeout=180)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--baseline", type=Path,
                        help="Optional separate candidate-parent checkout for byte-identity and failure regression")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        stage = Path(temp)
        ext = ".exe" if os.name == "nt" else ""
        current = stage/("thermal"+ext)
        compile_probe(ROOT, current)
        columns = capture(current, "columns").stdout
        if len(columns.splitlines()) != 42:
            raise ValueError("Incomplete analytic matrix")
        capture(current, "write", stage/"debt.bin")
        replay = capture(current, "read", stage/"debt.bin").stdout
        capture(current, "reference", stage/"default.bin")
        checkpoint = (stage/"default.bin").read_bytes()
        result = [replay.strip(), f"default_4h_sha256,{hashlib.sha256(checkpoint).hexdigest()}"]
        if args.baseline:
            prior = stage/("baseline"+ext)
            compile_probe(args.baseline.resolve(), prior)
            failed = capture(prior, "columns", check=False)
            if not failed.returncode or not any(message in failed.stderr for message in (
                    "Stiff thermal contrast disagrees", "Transition outside bounded pair")):
                raise ValueError("Baseline did not reproduce the thin-column regression")
            capture(prior, "reference", stage/"prior.bin")
            if checkpoint != (stage/"prior.bin").read_bytes():
                raise ValueError("Historical defaults diverge across four-hour evolution")
            result.append("baseline_default_comparison,byte_identical")
            historical = capture(prior, "write", stage/"bad.bin", check=False)
            if not historical.returncode or "Nonphysical temperature" not in historical.stderr:
                raise ValueError("Baseline did not reproduce nonphysical accepted input")
            result.append("baseline_thin_replay,reproduced_invalid_state")
        else:
            result.append("baseline_comparison,not_run")
    (args.output/"thin_air_columns.csv").write_text("case,relaxation_number,dt_s,initial_air_anomaly_K,"
        "air_capacity_J_m2_K,measured_contrast_K,continuous_contrast_K,energy_residual_J_m2\n"+columns,
        encoding="utf-8", newline="\n")
    report = "\n".join(result)+"\n"
    (args.output/"thin_air_replay.txt").write_text(report, encoding="utf-8", newline="\n")
    print(report, end="")


if __name__ == "__main__":
    main()
