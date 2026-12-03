"""Run the production-kernel climate ledger and audit reproducible CSVs (Python 3, C++20)."""
import argparse
import cmath
import csv
import math
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "Source" / "StarProject"
BASELINE = HERE.parents[1] / "Docs" / "EnvironmentValidation"
BODIES = ("Meridian", "Ferrum", "Rime", "Cinder")
REGIONS = ("global", "night", "high_latitude")
LABEL = "body config rings rotation".split()
LEDGER = LABEL + ("region area_fraction absorbed_SW_W_m2 down_IR_W_m2 surface_emission_W_m2 "
                  "sensible_to_air_W_m2 surface_storage_W_m2 air_storage_W_m2 latent_release_W_m2 "
                  "phase_sensible_to_surface_W_m2 enthalpy_import_W_m2 capacity_import_W_m2_K "
                  "gas_import_kg_m2_s inward_enthalpy_W_m2 outward_enthalpy_W_m2 "
                  "inward_capacity_W_m2_K outward_capacity_W_m2_K reference_anomaly_import_W_m2 "
                  "swept_storage_W_m2 swept_mass_kg_m2_s numerical_residual_W_m2 relative_residual").split()
CLIMATE = LABEL + ("mean_ground_K mean_air_K rms_wind_m_s mean_air_dust_kg_m2 "
                   "tropical_minus_high_lat_ground_K site_diurnal_range_K site_harmonic_amplitude_K "
                   "site_harmonic_lag_h inventory_max_relative peak_cell_thermal_residual_W_m2").split()


def write(path, header, rows):
    with path.open("w", encoding="utf-8", newline="") as out:
        writer = csv.writer(out, lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def run_case(binary, case):
    body, rings, rotations, config = case
    result = subprocess.run([binary, str(body), str(rings), str(rotations), config],
                            check=True, capture_output=True, text=True, timeout=900)
    records = {"ledger": [], "climate": []}
    for kind, *fields in csv.reader(result.stdout.splitlines()):
        header = LEDGER if kind == "ledger" else CLIMATE
        if len(fields) != len(header) or fields[:3] != [BODIES[body], config, str(rings)]:
            raise ValueError(f"Unexpected {kind} report for {case}")
        row = dict(zip(header, fields))
        vals = [float(row[k]) for k in header if k not in {"body", "config", "region"}]
        if not all(map(math.isfinite, vals)):
            raise ValueError(f"Nonfinite diagnostic {case}")
        records[kind].append(row)
    for r in range(1, rotations + 1):
        if [row["region"] for row in records["ledger"] if int(row["rotation"]) == r] != list(REGIONS):
            raise ValueError(f"Missing regional budgets for {case}")
    if [int(row["rotation"]) for row in records["climate"]] != list(range(1, rotations + 1)):
        raise ValueError(f"Missing climate rotations for {case}")
    return records


def check_ledgers(rows):
    with (BASELINE / "day_night_heat.csv").open() as src:
        historic = {(BODIES[int(r["body"])], int(r["rings"])): float(r["net_into_night_W_m2"])
                    for r in csv.DictReader(src)}
    release = 0.
    for row in rows:
        v = lambda name: float(row[name])
        ground = (v("absorbed_SW_W_m2") + v("down_IR_W_m2") - v("surface_emission_W_m2")
                  - v("sensible_to_air_W_m2") + v("latent_release_W_m2") + v("phase_sensible_to_surface_W_m2"))
        air = v("enthalpy_import_W_m2") + v("sensible_to_air_W_m2") - v("phase_sensible_to_surface_W_m2")
        if abs(v("surface_storage_W_m2") - ground) > 1e-6 or abs(v("air_storage_W_m2") - air) > 1e-6:
            raise ValueError("Individual reservoir budget failed")
        if row["config"] == "reference" and row["region"] == "night" and int(row["rotation"]) == 1:
            baseline = historic[row["body"], int(row["rings"])]
            if abs(v("enthalpy_import_W_m2") - baseline) > 5e-6:
                raise ValueError("Archived independent terminator-flux regression")
        if row["config"] == "frost" and row["region"] == "global" and int(row["rotation"]) == 1:
            release = v("latent_release_W_m2")
    if release < 1.:
        raise ValueError("Synthetic CO2 case did not exercise phase exchange")


def ferrum_rows(ledgers):
    temperatures = (0., 250., 280., 300., 310., 330.)
    for row in ledgers:
        if row["body"] != "Ferrum" or row["region"] != "night":
            continue
        f = lambda field: float(row[field])
        hin, hout = f("inward_enthalpy_W_m2"), f("outward_enthalpy_W_m2")
        cin, cout = f("inward_capacity_W_m2_K"), f("outward_capacity_W_m2_K")
        net, cap = hin - hout, cin - cout
        if min(cin, cout) <= 0. or abs(cap) < 1e-12:
            raise ValueError("Cannot resolve directional means and crossing temperature")
        for ref in temperatures:
            anomaly = (hin-ref*cin) - (hout-ref*cout)
            # Compute from directional terms, and compare with the direct C++ signed-flux ledger.
            if ref == 310. and abs(anomaly-f("reference_anomaly_import_W_m2")) > 1e-8:
                raise ValueError("Reference decomposition does not match the signed ledger")
            counterflow = min(cin, cout)*(hin/cin-hout/cout)
            imbalance = cap*((hin/cin if cap > 0. else hout/cout)-ref)
            if abs(counterflow+imbalance-anomaly) > 1e-9:
                raise ValueError("Counterflow and unbalanced mass decomposition failed")
            yield [row["config"], row["rings"], row["rotation"], ref, net, cap, f("gas_import_kg_m2_s"),
                   hin/cin, hout/cout, net/cap, anomaly, counterflow, imbalance]


def linear_columns():
    # Synthetic harmonic response of two well-mixed reservoirs; no horizontal wind or phase change.
    # Authored values are cross-checked against solver source and documented. Vary one scale at a time.
    parameters = [
        (1500.,4.01e17,252.,29.,320000.,(.25,.74,.01)),
        (4900.,3.17e17,310.,19.,170000.,(.09,.89,.02)),
        (2200.,6.09e17,126.,44.,290000.,(.99,0.,.01)),
        (3400.,3.87e15,278.,33.,220000.,(.02,.97,.01))]
    for name, (radius, mass, temp, period, skin, gas) in zip(BODIES, parameters):
        molecular = sum(x*m for x, m in zip(gas, (.0280134,.0440095,.039948)))
        cp = sum(x*c for x, c in zip(gas, (29.12,37.13,20.79))) / molecular
        capacity = mass*cp/(4*math.pi*(radius*1000)**2)
        for tag, timescale, skincap, aircap in (
                ("reference",1.,1.,1.),("faster_forcing",.5,1.,1.),("slower_forcing",2.,1.,1.),
                ("light_skin",1.,.5,1.),("heavy_skin",1.,2.,1.),("light_air",1.,1.,.75)):
            omega = 2*math.pi/(period*timescale*3600)
            soil = skin*skincap
            air = capacity*aircap
            h = 2.8
            damping = 4*5.670374419e-8*temp**3
            z = 1j*omega
            # Surface and air complex amplitudes per one W/m2 incident first harmonic.
            ts = (z*air+h)/((z*soil+damping+h)*(z*air+h)-h*h)
            ta = h*ts/(z*air+h)
            if abs(z*soil*ts+damping*ts+h*(ts-ta)-1) > 1e-11 or abs(z*air*ta-h*(ts-ta))>1e-11:
                raise ValueError("Linear harmonic equations do not close")
            yield [name,tag,period*timescale,soil,air,abs(ts),abs(ta),-cmath.phase(ts)/omega/3600]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--binary", type=Path, help="Use a precompiled ClimateLedger executable")
    parser.add_argument("--jobs", type=int, default=2, choices=range(1, 9))
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    durations = ((32, 4, 1), (64, 16, 4), (32, 4, 1), (32, 4, 1))
    cases = [(body, rings, rotations, "reference") for body in range(4)
             for rings, rotations in zip((6, 12, 24), durations[body])]
    cases += [(body, 6, 4, "warm") for body in range(4)]
    cases += [(1, 6, 4, c) for c in ("light","argon","tilted","dt30","fast_sun")]
    cases += [(2, 6, 2, "frost")]
    with tempfile.TemporaryDirectory() as temp:
        binary = (args.binary.resolve() if args.binary else Path(temp) / ("climate.exe" if os.name=="nt" else "climate"))
        if not args.binary:
            cxx = os.environ.get("CXX", "c++")
            subprocess.run([cxx,"-std=c++20","-O2","-I",HERE/"Standalone","-I",SOURCE,HERE/"ClimateLedger.cpp",
                            SOURCE/"SurveyWeather.cpp",SOURCE/"SurveyAtmosphereModel.cpp","-o",binary], check=True)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            results = list(pool.map(lambda case: run_case(binary, case), cases))
    ledgers = [row for group in results for row in group["ledger"]]
    climate = [row for group in results for row in group["climate"]]
    check_ledgers(ledgers)
    ferrum = list(ferrum_rows(ledgers))
    write(args.output/"energy.csv", LEDGER, ([r[k] for k in LEDGER] for r in ledgers))
    write(args.output/"climate.csv", CLIMATE, ([r[k] for k in CLIMATE] for r in climate))
    write(args.output/"ferrum.csv",
          "config rings rotation reference_K true_net_W_m2 net_capacity_W_m2_K net_mass_kg_m2_s incoming_K outgoing_K crossing_K anomaly_W_m2 matched_capacity_W_m2 unmatched_capacity_anomaly_W_m2".split(),
          ferrum)
    write(args.output/"harmonic.csv",
          "body config forcing_period_h skin_J_m2_K air_J_m2_K surface_gain_K_per_W_m2 air_gain_K_per_W_m2 surface_lag_h".split(),
          linear_columns())
    print(f"{len(cases)} cases, {len(climate)} body rotations, {len(ledgers)} closed regional budgets")


if __name__ == "__main__":
    main()
