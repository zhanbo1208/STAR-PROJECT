"""Build the production atmosphere and weather sources and run repeatable CPU experiments."""
import argparse
import csv
import os
from pathlib import Path
import platform
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "Source" / "StarProject"
SUMMARY = ("body rings cells dt_s rotations steps ground_min_K ground_max_K air_min_K air_max_K "
           "wind_max_m_s suspended_min_kg_m2 suspended_max_kg_m2 inventory_max_rel tangent_max_m_s "
           "init_us step_mean_us sample_mean_us pack_mean_us packed_bytes globe_bytes").split()
REFINE = ("body rings ground_30_15_K ground_15_7p5_K wind_30_15_m_s wind_15_7p5_m_s "
          "dust_30_15_kg_m2 dust_15_7p5_kg_m2").split()


def run(*args):
    return subprocess.check_output(list(map(str, args)), text=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Directory for CSV reports and time series")
    parser.add_argument("--rotations", type=int, default=10, choices=range(1, 101), metavar="1..100")
    args = parser.parse_args()
    dest = args.output.resolve()
    dest.mkdir(parents=True, exist_ok=True)
    cxx = os.environ.get("CXX", "c++")
    flags = ["-std=c++20", "-O2", "-I", HERE / "Standalone", "-I", SOURCE]
    with tempfile.TemporaryDirectory() as temp:
        hydro = Path(temp) / "hydro"
        kernel = Path(temp) / "weather"
        run(cxx, *flags, HERE / "Hydrostatic.cpp", SOURCE / "SurveyAtmosphereModel.cpp", "-o", hydro)
        run(cxx, *flags, HERE / "WeatherExperiment.cpp", SOURCE / "SurveyWeather.cpp",
            SOURCE / "SurveyAtmosphereModel.cpp", "-o", kernel)
        (dest / "hydrostatic.txt").write_text(run(hydro))
        for test in ("EnvironmentClockTest", "ClockWeatherReplay", "WeatherOperators"):
            binary = Path(temp) / test
            inputs = [] if test == "EnvironmentClockTest" else [SOURCE / "SurveyWeather.cpp", SOURCE / "SurveyAtmosphereModel.cpp"]
            run(cxx, *flags, HERE / f"{test}.cpp", *inputs, "-o", binary)
            (dest / f"{test}.txt").write_text(run(binary))
        with (dest / "summary.csv").open("w", newline="") as summary, (dest / "refinement.csv").open("w", newline="") as refinement:
            totals, errors = csv.writer(summary, lineterminator="\n"), csv.writer(refinement, lineterminator="\n")
            totals.writerow(SUMMARY)
            errors.writerow(REFINE)
            for rings in (6, 12, 24):
                (dest / f"rings-{rings}").mkdir(exist_ok=True)
                for body in range(4):
                    rotations = args.rotations if rings == 12 else 1
                    row = run(kernel, "run", body, rotations, rings, 15, dest / f"rings-{rings}")
                    totals.writerow(row.strip().split(","))
                    errors.writerow(run(kernel, "refine", body, rings).strip().split(","))
                    print(row, end="", flush=True)
    print(platform.platform(), run(cxx, "--version").splitlines()[0], sep="\n")


if __name__ == "__main__":
    main()
