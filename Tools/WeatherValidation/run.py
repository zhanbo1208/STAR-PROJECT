"""Build the production atmosphere and weather sources and run repeatable CPU experiments."""
import argparse
import csv
import hashlib
import math
import os
from pathlib import Path
import platform
import subprocess
import sys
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


def spatial_comparison(dest):
    """Compare the same equatorial observation times within rotation one."""
    variables = ("site_ground_K", "site_air_K", "site_wind_m_s", "site_dust_optical_depth")
    with (dest / "spatial.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["body", "rings_a", "rings_b", *("rms_" + field for field in variables)])
        for body in ("Meridian", "Ferrum", "Rime", "Cinder"):
            runs = {}
            for rings in (6, 12, 24):
                with (dest / f"rings-{rings}" / f"series-{body}.csv").open() as series:
                    runs[rings] = {r["seconds"]: r for r in csv.DictReader(series) if float(r["rotation"]) <= 1}
            for a, b in ((6, 12), (12, 24)):
                times = runs[a].keys()
                if times != runs[b].keys() or len(times) != 25:
                    raise ValueError(f"unaligned sampling for {body}")
                errors = []
                for field in variables:
                    square_sum = sum((float(runs[a][t][field]) - float(runs[b][t][field]))**2 for t in times)
                    errors.append(math.sqrt(square_sum / len(times)))
                writer.writerow([body, a, b, *errors])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Directory for CSV reports and time series")
    parser.add_argument("--rotations", type=int, default=10, choices=range(1, 101), metavar="1..100")
    parser.add_argument("--ferrum-heat-series", action="store_true",
                        help="Also measure Ferrum night-side heat transport for 32 rotations at three resolutions")
    parser.add_argument("--aerosol-coverage", action="store_true",
                        help="Also sweep sparse and near-global active aerosol source coverage")
    parser.add_argument("--aerosol-mixing", action="store_true",
                        help="Also sweep the supported dust diffusivity range with 50% active sources")
    parser.add_argument("--aerosol-residence", action="store_true",
                        help="Also sweep particle residence time with 50% active sources")
    parser.add_argument("--particle-residence", action="store_true",
                        help="Also invert quiet-air residence into particle-size bounds")
    parser.add_argument("--particle-optics", action="store_true",
                        help="Also map residence-compatible spheres to 550 nm extinction")
    parser.add_argument("--particle-distribution", action="store_true",
                        help="Also integrate ten-year settling and optics over lognormal modes")
    parser.add_argument("--particle-visibility", action="store_true",
                        help="Also convert distribution optics into altitude visibility bounds")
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
        for test in ("EnvironmentClockTest", "CloudForcingTest", "ClockWeatherReplay", "WeatherOperators", "TransportExperiment"):
            binary = Path(temp) / test
            inputs = []
            if test in ("ClockWeatherReplay", "WeatherOperators", "TransportExperiment"):
                inputs = [SOURCE / "SurveyWeather.cpp", SOURCE / "SurveyAtmosphereModel.cpp"]
            run(cxx, *flags, HERE / f"{test}.cpp", *inputs, "-o", binary)
            (dest / f"{test}.txt").write_text(run(binary))
        for probe, report in (
            ("ThermalBudget", "thermal_budget.csv"),
            ("RegionalHeat", "regional_heat.csv"),
            ("TiltedHeat", "tilted_heat.csv"),
            ("DustAdvection", "dust_advection.csv"),
            ("OpticalPaths", "optical_paths.csv"),
            ("DayNightHeat", "day_night_heat.csv"),
            ("AerosolSupport", "aerosol_support.csv"),
        ):
            binary = Path(temp) / probe
            run(cxx, *flags, HERE / f"{probe}.cpp", SOURCE / "SurveyWeather.cpp",
                SOURCE / "SurveyAtmosphereModel.cpp", "-o", binary)
            probe_args = [args.rotations] if probe == "AerosolSupport" else []
            (dest / report).write_text(run(binary, *probe_args))
            if probe == "DayNightHeat" and args.ferrum_heat_series:
                (dest / "ferrum_heat_series.csv").write_text(run(binary, "ferrum-series"))
        if args.aerosol_coverage:
            coverage = Path(temp) / "AerosolCoverage"
            run(cxx, *flags, HERE / "AerosolCoverage.cpp", SOURCE / "SurveyWeather.cpp",
                SOURCE / "SurveyAtmosphereModel.cpp", "-o", coverage)
            sparse = run(coverage, args.rotations).splitlines()
            dense = run(coverage, args.rotations, "dense").splitlines()
            rows = sparse[1:] + dense[1:]
            body_order = {"Meridian": 0, "Ferrum": 1, "Rime": 2}
            rows.sort(key=lambda row: (body_order[row.split(",", 1)[0]], float(row.split(",")[4])))
            (dest / "aerosol_coverage.csv").write_text(sparse[0] + "\n" + "\n".join(rows) + "\n")
        if args.aerosol_mixing:
            mixing = Path(temp) / "AerosolMixing"
            run(cxx, *flags, HERE / "AerosolMixing.cpp", SOURCE / "SurveyWeather.cpp",
                SOURCE / "SurveyAtmosphereModel.cpp", "-o", mixing)
            (dest / "aerosol_mixing.csv").write_text(run(mixing, args.rotations))
        if args.aerosol_residence:
            residence = Path(temp) / "AerosolResidence"
            run(cxx, *flags, HERE / "AerosolResidence.cpp", SOURCE / "SurveyWeather.cpp",
                SOURCE / "SurveyAtmosphereModel.cpp", "-o", residence)
            base = run(residence, args.rotations).splitlines()
            extended = run(residence, args.rotations, "long").splitlines()
            rows = base[1:] + extended[1:]
            body_order = {"Meridian": 0, "Ferrum": 1, "Rime": 2}
            rows.sort(key=lambda row: (body_order[row.split(",", 1)[0]], float(row.split(",")[3])))
            (dest / "aerosol_residence.csv").write_text(base[0] + "\n" + "\n".join(rows) + "\n")
        if args.particle_residence:
            particle = Path(temp) / "ParticleResidence"
            run(cxx, *flags, HERE / "ParticleResidence.cpp",
                SOURCE / "SurveyAtmosphereModel.cpp", "-o", particle)
            (dest / "particle_residence.csv").write_text(run(particle))
        if args.particle_optics:
            residence_csv = dest / "particle_residence.csv"
            if not residence_csv.exists():
                residence_csv = HERE.parents[1] / "Docs" / "EnvironmentValidation" / "particle_residence.csv"
            (dest / "particle_optics.csv").write_text(run(
                sys.executable, HERE / "ParticleOptics.py", residence_csv))
        if args.particle_distribution:
            residence_csv = dest / "particle_residence.csv"
            if not residence_csv.exists():
                residence_csv = HERE.parents[1] / "Docs" / "EnvironmentValidation" / "particle_residence.csv"
            (dest / "particle_distribution.csv").write_text(run(
                sys.executable, HERE / "ParticleDistribution.py", residence_csv))
        if args.particle_visibility:
            residence_csv = dest / "particle_residence.csv"
            if not residence_csv.exists():
                residence_csv = HERE.parents[1] / "Docs" / "EnvironmentValidation" / "particle_residence.csv"
            distribution_csv = dest / "particle_distribution.csv"
            if not distribution_csv.exists():
                distribution_csv = HERE.parents[1] / "Docs" / "EnvironmentValidation" / "particle_distribution.csv"
            (dest / "particle_visibility.csv").write_text(run(
                sys.executable, HERE / "ParticleVisibility.py", distribution_csv, residence_csv))
        expedition = SOURCE.parents[1] / "Playtests/MissionGuidance/Source/StarProject"
        for probe, report in (
            ("RedbankPlume", "redbank_plume.csv"),
            ("RedbankExchange", "redbank_exchange.csv"),
            ("RedbankLayer", "redbank_layer.csv"),
        ):
            binary = Path(temp) / probe
            terrain = []
            if probe == "RedbankLayer":
                terrain = ["-I", HERE / "Standalone/Terrain", expedition / "SurveyTerrain.cpp",
                           expedition / "SurveySystemCoordinates.cpp"]
            run(cxx, "-std=c++20", "-O2", *terrain, "-I", HERE / "Standalone", "-I", expedition,
                HERE / f"{probe}.cpp", expedition / "RedbankDust.cpp",
                expedition / "SurveyWeather.cpp", expedition / "SurveyAtmosphereModel.cpp", "-o", binary)
            (dest / report).write_text(run(binary))
            if probe == "RedbankLayer":
                (dest / "redbank_terrain.csv").write_text(run(binary, "terrain"))
        sensitivity = Path(temp) / "RedbankSensitivity"
        run(cxx, "-std=c++20", "-O2", "-I", HERE / "Standalone/Terrain",
            "-I", HERE / "Standalone", "-I", expedition,
            HERE / "RedbankSensitivity.cpp", expedition / "RedbankDust.cpp",
            expedition / "SurveyTerrain.cpp", expedition / "SurveySystemCoordinates.cpp",
            expedition / "SurveyWeather.cpp", expedition / "SurveyAtmosphereModel.cpp",
            "-o", sensitivity)
        (dest / "redbank_sensitivity.csv").write_text(run(sensitivity))
        with (dest / "redbank_replay.csv").open("w", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(("case", "checkpoint_s", "final_s", "final_inventory_kg", "final_state_sha256"))
            for case in ("gain", "loss"):
                prefix = Path(temp) / case
                for mode in ("write", "resume"):
                    run(Path(temp) / "RedbankExchange", mode, case, prefix)
                reference = prefix.with_suffix(".write").read_bytes()
                if prefix.with_suffix(".resume").read_bytes() != reference:
                    raise ValueError(f"Redbank {case} restart diverged from continuous run")
                mass = sum(map(float, reference.splitlines()[-26:]))
                if (case == "gain" and mass <= 320.) or (case == "loss" and mass >= 320.):
                    raise ValueError(f"Unexpected mine inventory for {case}")
                writer.writerow((case, 555, 1080, f"{mass:.9f}", hashlib.sha256(reference).hexdigest()))
        with (dest / "initial_sensitivity.csv").open("w", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow("body peak_air_K rms_air_K rms_wind_m_s max_degrees_above_0p01K".split())
            for body in range(4):
                writer.writerow(run(kernel, "perturb", body).strip().split(","))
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
    spatial_comparison(dest)
    print(platform.platform(), run(cxx, "--version").splitlines()[0], sep="\n")


if __name__ == "__main__":
    main()
