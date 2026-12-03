"""Build the live numerical exporter, validate its output and atomically publish a recording."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rings", choices=(6, 12, 24), type=int, default=6)
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    source = ROOT / "Source/StarProject"
    with tempfile.TemporaryDirectory() as build, tempfile.TemporaryDirectory(dir=args.output.parent) as output:
        binary = Path(build) / ("weather-map.exe" if os.name == "nt" else "weather-map")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-I", HERE.parent / "Standalone",
                        "-I", source, HERE / "Export.cpp", source / "SurveyWeather.cpp",
                        source / "SurveyAtmosphereModel.cpp", "-o", binary], check=True)
        recording = Path(output) / "recording.json"
        with recording.open("wb") as out:
            subprocess.run([binary, str(args.rings)], stdout=out, check=True, timeout=600)
        subprocess.run(["node", HERE / "validate.cjs", recording], check=True)
        recording.replace(args.output)


if __name__ == "__main__":
    main()

