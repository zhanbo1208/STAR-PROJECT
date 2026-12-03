"""Build and bind the host probe against this checkout's production source."""
from array import array
import ctypes as ct
import os
import shutil
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent
SOURCE = TOOLS.parents[1] / "Playtests/MissionGuidance/Source/StarProject"
DOUBLE = ct.POINTER(ct.c_double)
INT = ct.POINTER(ct.c_int)
HANDLE = ct.c_void_p


def build(directory):
    directory = Path(directory).resolve()
    directory.mkdir(parents=True, exist_ok=True)
    win = os.name == "nt"
    extension = ".dll" if win else (".dylib" if sys.platform == "darwin" else ".so")
    library = directory / ("regional" + extension)
    engine_sources = [SOURCE / name for name in ("RedbankDust.cpp", "SurveyTerrain.cpp",
                      "SurveySystemCoordinates.cpp", "SurveyWeather.cpp", "SurveyAtmosphereModel.cpp")]
    includes = [TOOLS / "Standalone/Terrain", TOOLS / "Standalone", SOURCE, TOOLS]
    compiler = os.environ.get("CXX", "cl" if win else "c++")
    msvc = Path(compiler).name.lower() in {"cl", "cl.exe"}
    options = ["/nologo", "/std:c++20", "/O2", "/EHsc"] if msvc else ["-std=c++20", "-O2"]
    options += [("/I" if msvc else "-I") + str(path) for path in includes]
    args = [compiler, *options, *(["/LD"] if msvc else ["-shared", "-fPIC"]),
            HERE / "Bridge.cpp", *engine_sources]
    args += ["/Fe:" + str(library)] if msvc else ["-o", library]
    subprocess.run(args, cwd=directory, check=True)
    # The legacy executable produces actual RedbankReplay1 files for migration tests.
    legacy = directory / ("redbank_old.exe" if win else "redbank_old")
    args = [compiler, *options, TOOLS / "RedbankExchange.cpp", engine_sources[0], *engine_sources[-2:]]
    args += ["/Fe:" + str(legacy)] if msvc else ["-o", legacy]
    subprocess.run(args, cwd=directory, check=True)
    sensitivity = directory / ("redbank_sensitivity"+(".exe" if win else ""))
    args = [compiler, *options, TOOLS / "RedbankSensitivity.cpp", *engine_sources]
    args += ["/Fe:" + str(sensitivity)] if msvc else ["-o", sensitivity]
    subprocess.run(args, cwd=directory, check=True)
    return library


def buffer(values):
    return (ct.c_double * len(values)).from_buffer(values)


def load_library(path):
    path = str(Path(path).resolve())
    compiler = shutil.which(os.environ.get("CXX", "cl" if os.name=="nt" else "c++"))
    if os.name=="nt" and compiler:
        # ctypes uses restricted DLL search, including for the UCRT64 C++ runtime.
        with os.add_dll_directory(str(Path(compiler).resolve().parent)):
            return ct.CDLL(path)
    return ct.CDLL(path)


class Native:
    def __init__(self, library, rings):
        self.lib = load_library(library)
        for name, result, args in [
            ("create_parent", HANDLE, [ct.c_int]), ("destroy_parent", None, [HANDLE]),
            ("local_sun",ct.c_int,[ct.c_double,ct.c_double,DOUBLE]),
            ("parent_size", ct.c_int, [HANDLE]), ("initial_state", ct.c_int, [HANDLE, DOUBLE, DOUBLE, INT]),
            ("parent_read", ct.c_int, [HANDLE, DOUBLE, ct.c_int, DOUBLE]),
            ("parent_step", ct.c_int, [HANDLE, DOUBLE, ct.c_int, ct.c_double]),
            ("road_step", ct.c_int, [DOUBLE, ct.c_int, *([ct.c_double] * 6), DOUBLE]),
        ]:
            function = getattr(self.lib, name)
            function.restype, function.argtypes = result, args
        self.handle = self.lib.create_parent(rings)
        if not self.handle:
            raise ValueError("Unsupported research grid")
        self.rings = rings
        self.count = self.lib.parent_size(self.handle)
        self.initial = array("d", [0.0]) * self.count
        geometry, faces = (ct.c_double * 4)(), (ct.c_int * 2)()
        if not self.lib.initial_state(self.handle, buffer(self.initial), geometry, faces):
            self.close()
            raise ValueError("Invalid Ferrum geometry")
        self.area, self.capture, self.terrain_m, self.parent_height = geometry
        self.inlet, self.outlet = faces

    def close(self):
        if self.handle:
            self.lib.destroy_parent(self.handle)
            self.handle = None

    def terrain_incidence(self, halfwidth_m, phase):
        values = (ct.c_double * 6)()
        if not self.lib.local_sun(halfwidth_m,phase,values):
            raise ValueError("Invalid solar phase or slope stencil")
        return tuple(values)

    def wind(self, state):
        value = ct.c_double()
        if not self.lib.parent_read(self.handle, buffer(state), len(state), ct.byref(value)):
            raise ValueError("Invalid packed parent")
        return value.value

    def step(self, state, start):
        if not self.lib.parent_step(self.handle, buffer(state), len(state), start):
            raise ValueError("Invalid stepped parent")

    def road(self, values, totals, start, wind, column, available):
        state, flux = array("d", values), (ct.c_double * 2)()
        if not self.lib.road_step(buffer(state), len(state), *totals, start, wind, column, available, flux):
            raise ValueError("Invalid Redbank inventory")
        return list(state), tuple(flux)
