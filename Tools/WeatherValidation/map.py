"""Build the shared solver, sample every column, and draw its state after one rotation."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
source = here.parents[1] / "Source/StarProject"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("output", type=Path)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as temp:
    binary = Path(temp) / "weather-map"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-I", here / "Standalone",
                    "-I", source, source / "SurveyWeather.cpp", source / "SurveyAtmosphereModel.cpp",
                    here / "WeatherMap.cpp", "-o", binary], check=True)
    csv = args.output / "one_rotation.csv"
    with csv.open("w") as output:
        subprocess.run([binary], stdout=output, check=True)
    subprocess.run([sys.executable, here / "PlotWeather.py", csv, args.output / "one_rotation.png"], check=True)
