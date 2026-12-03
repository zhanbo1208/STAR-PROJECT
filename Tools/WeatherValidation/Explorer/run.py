"""Build the shared C++ kernels, verify synthetic frames, and export scout observations."""
import argparse
import csv
from decimal import Decimal
import io
import math
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[2] / "Source" / "StarProject"


def product(a, b):
    """Hamilton product, scalar first."""
    aw, ax, ay, az = a
    bw, bx, by, bz = b
    return (aw*bw - ax*bx - ay*by - az*bz, aw*bx + ax*bw + ay*bz - az*by,
            aw*by - ax*bz + ay*bw + az*bx, aw*bz + ax*by - ay*bx + az*bw)


def rotate(q, v):
    return product(product(q, (0., *v)), (q[0], -q[1], -q[2], -q[3]))[1:]


def rotation(angle, axis):
    return (math.cos(angle / 2), *(i * math.sin(angle / 2) for i in axis))


def unit(v):
    n = math.hypot(*v)
    return tuple(x / n for x in v)


def check_frames(contents):
    errors = {k: 0. for k in ("center_km", "velocity_kms", "pole_norm", "sun_norm", "site_sun_norm")}
    rows = list(csv.DictReader(io.StringIO(contents)))
    if len(rows) != 24 or len({(r["planet"], r["t_s"]) for r in rows}) != 24:
        raise ValueError("missing frame case")

    for row in rows:
        r = {k: float(v) for k, v in row.items()}
        def phase(period, phase0):
            cycles = (Decimal(row["t_s"]) % Decimal(row[period])) / Decimal(row[period])
            return math.tau * float(cycles + Decimal(row[phase0]) / Decimal(360))
        orbit = phase("orbit_s", "orbit0_deg")
        spin = phase("spin_s", "spin0_deg")
        node, tilt = map(math.radians, (r["node_deg"], r["tilt_deg"]))
        # Rz(node) Ry(tilt) Rz(spin); compose independent quaternion rotations.
        z, y = (0., 0., 1.), (0., 1., 0.)
        q = product(rotation(node, z), product(rotation(tilt, y), rotation(spin, z)))
        inverse = (q[0], -q[1], -q[2], -q[3])
        center = (r["radius_km"] * math.cos(orbit), r["radius_km"] * math.sin(orbit), 0.)
        speed = math.tau * r["radius_km"] / r["orbit_s"]
        velocity = (-speed * math.sin(orbit), speed * math.cos(orbit), 0.)
        site_inertial = rotate(q, (r["px_km"], r["py_km"], r["pz_km"]))
        direction = unit(rotate(inverse, tuple(-v for v in center)))
        at_site = unit(rotate(inverse, tuple(-a-b for a, b in zip(center, site_inertial))))
        for key, expected, columns in (
            ("center_km", center, ("cx_km", "cy_km", "cz_km")),
            ("velocity_kms", velocity, ("vx_kms", "vy_kms", "vz_kms")),
            ("pole_norm", rotate(q, z), ("polex", "poley", "polez")),
            ("sun_norm", direction, ("sunx", "suny", "sunz")),
            ("site_sun_norm", at_site, ("sitex", "sitey", "sitez")),
        ):
            errors[key] = max(errors[key], math.dist(expected, [r[col] for col in columns]))
    limits = dict(center_km=3.e-7, velocity_kms=2.e-13, pole_norm=3.e-15, sun_norm=3.e-15, site_sun_norm=3.e-15)
    for name, error in errors.items():
        if error > limits[name]:
            raise ValueError(f"{name}: error {error} exceeds {limits[name]}")
    return errors


def check_legs(contents):
    rows = list(csv.DictReader(io.StringIO(contents)))
    expected = {(str(body), t, scene) for body in range(4) for t in ("0", "1800") for scene in
                ("prospect_10km", "ascent_20km", "below_datum", "vacuum_10km")}
    if {(r["planet"], r["weather_s"], r["scenario"]) for r in rows} != expected or len(rows) != len(expected):
        raise ValueError("incomplete observer scenarios")
    for r in rows:
        if r["path_status"] == "integrated":
            tau, trans = float(r["tau550"]), float(r["transmission"])
            if not (0 <= trans <= 1 and tau >= 0 and abs(math.exp(-tau)-trans) <= 1.e-14):
                raise ValueError("invalid optical units or nonfinite result")
        elif r["path_status"] != "below_datum" or r["tau550"] or r["transmission"]:
            raise ValueError("invalid obscuration output")
        if not all(math.isfinite(float(r[k])) for k in ["target_pressure_pa", "target_temperature_k"]):
            raise ValueError("nonfinite reading")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    cxx = os.environ.get("CXX", "c++")
    with tempfile.TemporaryDirectory() as tmp:
        def build(name):
            executable = Path(tmp) / (name + (".exe" if os.name == "nt" else ""))
            subprocess.run([cxx, "-std=c++20", "-O2", "-I", HERE.parent / "Standalone", "-I", SOURCE,
                            HERE / (name + ".cpp"), SOURCE / "SurveyWeather.cpp", SOURCE / "SurveyAtmosphereModel.cpp",
                            "-o", executable], check=True)
            return executable
        executable = build("Experiment")
        frames, legs = [subprocess.check_output([executable, case], text=True) for case in ("frames", "legs")]
        forcing = subprocess.check_output([build("SeasonalForcing")], text=True)
        tiles = subprocess.check_output([build("RegionalTile")], text=True)
    errors = check_frames(frames)
    check_legs(legs)
    for data, key, keys, count in [(forcing, "ground_rms_delta_K", ("planet", "season_fraction"), 8),
                                    (tiles, "max_wind_error_ms", ("planet", "site", "half_width_deg"), 24)]:
        rows = list(csv.DictReader(io.StringIO(data)))
        if len(rows) != count or len({tuple(r[k] for k in keys) for r in rows}) != count:
            raise ValueError("missing or duplicated experimental cases")
        if any(not math.isfinite(float(r[key])) for r in rows):
            raise ValueError("nonfinite experiment output")
    args.output.mkdir(parents=True, exist_ok=True)
    for name, contents in [("frames.csv", frames), ("legs.csv", legs), ("forcing.csv", forcing), ("tiles.csv", tiles)]:
        (args.output / name).write_bytes(contents.encode("ascii"))
    print("24 frames, 32 observations, 8 forcing pairs and 24 regional tiles passed.")
    for name, error in errors.items():
        print(f"max {name} error {error:.6g}")


if __name__ == "__main__":
    main()
