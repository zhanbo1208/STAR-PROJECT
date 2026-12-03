"""Compile production snapshot methods and replay the weather state in a fresh CPU process."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
source = here.parents[2] / "Source" / "StarProject"
with tempfile.TemporaryDirectory() as temp:
    stage = Path(temp)
    for filename in ("SurveyEnvironmentSave.h", "SurveyEnvironmentSave.cpp"):
        shutil.copyfile(source / filename, stage / filename)
    # Resolve engine-only headers to the narrow adapter; retain the real solver and clock.
    for name in ("PlanetEnvironmentSubsystem.h", "SurveyEnvironmentSave.generated.h",
                 "SurveyCoordinates.h", "Misc/Crc.h"):
        header = stage / name
        header.parent.mkdir(exist_ok=True)
        header.write_text('#include "Adapter.h"\n')
    binary = stage / "replay"
    subprocess.run([
        os.environ.get("CXX", "c++"), "-O2", "-std=c++20",
        "-I", str(stage), "-I", str(here), "-I", str(here.parent / "Standalone"),
        "-I", str(source), str(here / "Replay.cpp"), str(stage / "SurveyEnvironmentSave.cpp"),
        str(source / "SurveyWeather.cpp"), str(source / "SurveyAtmosphereModel.cpp"),
        "-lz", "-o", str(binary)
    ], check=True)
    for mode in ("write", "read"):
        subprocess.run([binary, mode, stage / "checkpoint.bin"], check=True)
