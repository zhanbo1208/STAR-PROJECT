"""Build and verify the transport/remapping evidence from the shared kernel (C++20)."""
import argparse
import csv
import math
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
ARCHIVE = ROOT / "Docs" / "EnvironmentValidation"


def table(directory, name):
    with (directory / name).open(newline="", encoding="utf-8-sig") as stream:
        return list(csv.DictReader(stream))


def verify(directory):
    rows = table(directory, "transport.csv")
    schemes = ("donor", "fct", "linear_upwind", "linear_centred")
    cases = {(r["field"], r["route"], int(r["cells"]), r["scheme"], int(r["steps"])): r for r in rows}
    expected = {(field, route, n, scheme, 5236)
                for field in ("bell", "dipole") for route in ("z", "y", "oblique")
                for n in (74, 290, 1154) for scheme in schemes}
    expected.update((field, "y", 290, scheme, steps) for field, steps in
                    (("constant", 5236), ("dipole", 10472)) for scheme in schemes)
    if len(rows) != 80 or set(cases) != expected:
        raise ValueError("incomplete or duplicate manufactured trajectories")
    for row in rows:
        numbers = [float(v) for k, v in row.items() if k not in ("field", "route", "scheme")]
        if not all(map(math.isfinite, numbers)):
            raise ValueError("nonfinite trajectory metric")
        if float(row["min_kg_m2"]) < 0 or float(row["max_relative_inventory_error"]) > 1.e-11:
            raise ValueError("unchecked or failed physical invariant")
    for route in ("z", "y", "oblique"):
        for n in (74, 290, 1154):
            base = cases["bell", route, n, "fct", 5236]
            for scheme in schemes[2:]:
                candidate = cases["bell", route, n, scheme, 5236]
                if float(candidate["full_scaled_rms"]) >= float(base["full_scaled_rms"]):
                    raise ValueError("reconstructed scheme lost its plume RMS improvement")
    for scheme in schemes[2:]:
        fine = [float(cases["dipole", "y", n, scheme, 5236]["full_scaled_rms"])
                for n in (74, 290, 1154)]
        if not fine[0] > fine[1] > fine[2]:
            raise ValueError("polar dipole failed grid refinement")
    reference_sets = [
        ("baseline_dust.csv", "dust_advection.csv", ("axis", "rings", "method"),
         ("full_turn_relative_L1", "quarter_centroid_error_deg", "full_turn_peak_retention")),
        ("baseline_heat.csv", "tilted_heat.csv", ("rings", "face_rule", "wind_m_s", "steps"),
         ("rms_K", "polar_rms_K")),
        ("baseline_faces.csv", "FaceQuadrature/transport.csv", ("rings", "face_rule", "flow"),
         ("uniform_error_or_dimensionless_divergence", "tracer_rms")),
        ("baseline_zonal.csv", "zonal_transport.csv", ("experiment", "rings", "dt_s"),
         ("rms_kg_m2", "max_error_kg_m2")),
    ]
    for fresh, old, keys, columns in reference_sets:
        key = lambda r: tuple(r[k] for k in keys)
        original = {key(r): r for r in table(ARCHIVE, old)}
        run = table(directory, fresh)
        if set(map(key, run)) != set(original) or len(run) != len(original):
            raise ValueError(f"baseline cases changed in {fresh}")
        for r in run:
            for name in columns:
                if not math.isclose(float(r[name]), float(original[key(r)][name]),
                                    rel_tol=2.e-7, abs_tol=2.e-12):
                    raise ValueError(f"{fresh} differs at {key(r)} {name}")
    limits = table(directory, "limits.csv")
    expected_limits = {(r, s) for r in range(4, 49) for s in schemes[2:]}
    observed_limits = {(int(r["rings"]), r["scheme"]) for r in limits}
    if len(limits) != len(expected_limits) or observed_limits != expected_limits:
        raise ValueError("incomplete supported-grid sweep")
    for row in limits:
        if (row["default_reinit_parity"] != "1" or not float(row["min_kg_m2"]) >= 0
                or not 0 <= float(row["max_relative_inventory_error"]) < 1.e-11):
            raise ValueError("grid-limit/return-to-default regression")
    for tag in ("upwind", "centred"):
        stress = table(directory, f"stress_{tag}.csv")
        if len(stress) != 4 or {r["body"] for r in stress} != {"0", "1", "2", "3"}:
            raise ValueError("incomplete coupled stress matrix")
        if any(not (0 <= float(r["inventory_relative_error"]) < 1.e-11) for r in stress):
            raise ValueError("long-run closed inventory regression")
    remap = table(directory, "remap.csv")
    if len(remap) != 6 or any(not (0 <= float(r["max_inventory_relative_error"]) < 1.e-12) for r in remap):
        raise ValueError("remapping error")
    layers = table(directory, "layer_transport.csv")
    expected = {(planet, "authored", 290) for planet in ("Meridian", "Ferrum", "Rime", "Cinder")}
    expected.update(("Meridian", "polar", n) for n in (74, 290, 1154))
    expected.add(("Meridian", "still", 290))
    if len(layers) != len(expected) or {(r["planet"], r["wind"], int(r["cells"])) for r in layers} != expected:
        raise ValueError("incomplete horizontal layer experiment")
    for row in layers:
        if not (0 <= float(row["max_relative_budget_error"]) < 1.e-11
                and 0 <= float(row["max_native_normalized_column_difference"]) < 1.e-10
                and float(row["max_ground_change"]) == 0):
            raise ValueError("parent/layer transport mismatch")
    actual = table(directory, "native_remap.csv")
    if len(actual) != 64 or any(not (0 <= float(r["relative_inventory_drift"]) < 1.e-12) for r in actual):
        raise ValueError("native column remapping error")
    print("PASS 80 trajectories, 90 supported-grid checks, 4 independent baseline suites, 8 ten-rotation restarts, "
          "6 grid transitions, 64 remapped native columns and 8 horizontal layer cases")


def build_and_run(compiler, output):
    output.mkdir(parents=True, exist_ok=True)
    msvc = Path(compiler).stem.lower() == "cl"
    includes = [HERE / "Standalone", ROOT / "Source" / "StarProject"]
    flags = ["/nologo", "/EHsc", "/O2", "/std:c++20", "/utf-8"] if msvc else ["-O2", "-std=c++20"]
    flags.extend(("/I" if msvc else "-I") + str(p) for p in includes)
    with tempfile.TemporaryDirectory(prefix="star-transport-") as tmp:
        work = Path(tmp)
        objects = []
        def run(command, destination=None):
            if destination is None:
                subprocess.run(command, cwd=work, check=True, timeout=600)
            else:
                with destination.open("wb") as stream:
                    subprocess.run(command, cwd=work, stdout=stream, check=True, timeout=600)
        for stem in ("SurveyWeather", "SurveyAtmosphereModel"):
            obj = work / (stem + (".obj" if msvc else ".o"))
            source = ROOT / "Source" / "StarProject" / (stem + ".cpp")
            out = ["/Fo" + str(obj)] if msvc else ["-o", obj]
            run([compiler, *flags, "/c" if msvc else "-c", source, *out])
            objects.append(obj)
        executables = {}
        for name in ("PhaseIITransport", "FaceQuadrature", "DustAdvection", "TiltedHeat", "TransportExperiment", "LayerTransport/Experiment"):
            exe = work / (name.replace("/", "_") + (".exe" if sys.platform == "win32" else ""))
            run([compiler, *flags, HERE / (name + ".cpp"), *objects, *(
                ["/Fe:" + str(exe)] if msvc else ["-o", exe])])
            executables[name] = exe
        experiments = (
            ("PhaseIITransport", [], "transport.csv"),
            ("LayerTransport/Experiment", [], "layer_transport.csv"),
            ("PhaseIITransport", ["cost"], "cost.csv"),
            ("PhaseIITransport", ["limits"], "limits.csv"),
            ("PhaseIITransport", ["remap-fixture"], "fixture.csv"),
            ("DustAdvection", [], "baseline_dust.csv"),
            ("TiltedHeat", [], "baseline_heat.csv"),
            ("TransportExperiment", [], "baseline_zonal.csv"),
            ("FaceQuadrature", ["transport"], "baseline_faces.csv"),
            ("FaceQuadrature", ["stress-linear-upwind"], "stress_upwind.csv"),
            ("FaceQuadrature", ["stress-linear-centred"], "stress_centred.csv"),
        )
        for tool, args, name in experiments:
            run([executables[tool], *args], work / name)
        remap = HERE / "ConservativeGridRemap.py"
        run([sys.executable, remap], work / "remap.csv")
        run([sys.executable, remap, "--fixture", work / "fixture.csv"], work / "native_remap.csv")
        verify(work)
        for f in work.glob("*.csv"):
            if f.name != "fixture.csv":
                shutil.copyfile(f, output / f.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="output directory or archived result directory")
    parser.add_argument("--check-only", action="store_true", help="verify existing result tables")
    parser.add_argument("--compiler", default="c++", help="C++20 compiler, e.g. g++ or cl in a developer shell")
    args = parser.parse_args()
    if args.check_only:
        verify(args.directory.resolve())
    else:
        build_and_run(args.compiler, args.directory.resolve())
