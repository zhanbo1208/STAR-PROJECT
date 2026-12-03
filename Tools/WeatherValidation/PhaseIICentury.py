"""Run the four archived century cases once and compare physical (not timing) fields."""
import argparse
import csv
import hashlib
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SOURCE = ROOT/"Source/StarProject"
ARCHIVED = ROOT/"Docs/EnvironmentValidation/century_replay.csv"
TOLERANCES = {
    "ground_min_K":1e-6, "ground_max_K":1e-6, "air_min_K":1e-6, "air_max_K":1e-6,
    "wind_max_m_s":1e-7, "suspended_min_kg_m2":1e-11, "suspended_max_kg_m2":1e-11,
    "inventory_max_rel":1e-9, "tangent_max_m_s":1e-9,
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--jobs", type=int, default=2, choices=(1,2,3,4))
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with ARCHIVED.open() as stream:
        reference = list(csv.DictReader(stream))
    if [r["body"] for r in reference] != ["Meridian","Ferrum","Rime","Cinder"]:
        raise ValueError("Missing or reordered century reference")
    with tempfile.TemporaryDirectory() as temp:
        stage = Path(temp)
        binary = stage/("weather.exe" if os.name=="nt" else "weather")
        subprocess.run([os.environ.get("CXX","c++"),"-std=c++20","-O2","-I",HERE/"Standalone","-I",SOURCE,
                        HERE/"WeatherExperiment.cpp",SOURCE/"SurveyWeather.cpp",SOURCE/"SurveyAtmosphereModel.cpp",
                        "-o",binary],check=True)
        def run_body(body):
            result = subprocess.run([binary,"run",str(body),"100","12","15",stage], check=True,
                                    text=True, capture_output=True, timeout=1200)
            values, = list(csv.reader(result.stdout.splitlines()))
            if len(values) != len(reference[body]):
                raise ValueError("Wrong number of century summary fields")
            return dict(zip(reference[body],values))
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            results = list(pool.map(run_body,range(4)))
    comparison = []
    for actual, historical in zip(results,reference):
        for field in ("body","rings","cells","dt_s","rotations","steps","packed_bytes"):
            if actual[field] != historical[field]:
                raise ValueError("Configuration mismatch for " + field)
        for field, tol in TOLERANCES.items():
            value, prior = float(actual[field]), float(historical[field])
            difference = abs(value-prior)
            if not difference <= tol or (field.endswith("_rel") and value > tol):
                raise ValueError(f"{actual['body']} {field} differences {difference} exceed {tol}")
            comparison.append([actual["body"],field,prior,value,difference,tol])
    with (args.output/"century.csv").open("w",newline="",encoding="utf-8") as stream:
        writer=csv.DictWriter(stream, fieldnames=list(reference[0]),lineterminator="\n")
        writer.writeheader()
        writer.writerows(results)
    with (args.output/"century_comparison.csv").open("w",newline="",encoding="utf-8") as stream:
        writer=csv.writer(stream,lineterminator="\n")
        writer.writerow(["body","field","archived","measured","absolute_difference","absolute_tolerance"])
        writer.writerows(comparison)
    print(f"{sum(int(r['steps']) for r in results):,} steps, {len(comparison)} accepted physical comparisons")
    print("Shared kernel sha256:",hashlib.sha256(
        (ROOT/"Playtests/MissionGuidance/Source/StarProject/SurveyWeatherKernel.inl").read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
