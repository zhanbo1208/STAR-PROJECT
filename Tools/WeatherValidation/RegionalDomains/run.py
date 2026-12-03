"""Verify conservative shared-cell exchange, replay, corruption, and genuine legacy migration."""
import argparse
from array import array
from copy import deepcopy
import csv
import io
import hashlib
import json
import math
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

from coupling import Coupled, DT, allocate, require, valley
from journal import canonical, decode, encode, migrate_redbank1, recover, write
from native import Native, build


def schedule(model):
    tick = model.state["tick"]
    if tick in (15, 41):
        model.activate("sheltered-basin", tick == 41)


def simulate(model, end):
    residual, maximum, timings = [], [], []
    while model.state["tick"] < end:
        schedule(model)
        dormant = deepcopy(model.state["domains"][1])
        start = time.perf_counter_ns()
        residual.append(model.step())
        timings.append((time.perf_counter_ns()-start)/1000.)
        maximum.append(abs(residual[-1]))
        if not dormant["active"]:
            require(dormant["stock"]==model.state["domains"][1]["stock"] and
                    dormant["flux"]==model.state["domains"][1]["flux"],"Dormant mass moved")
    return math.fsum(residual),max(maximum),timings


def analytic():
    for budget, expected in [(0., {"a":0., "b":0.}), (2.,{"a":.5,"b":1.5}),
                              (10., {"a":1.,"b":3.})]:
        for order in ({"a":1.,"b":3.},{"b":3.,"a":1.}):
            require(allocate(order,budget)==expected, "Incorrect proportional donor shares")
    # Independent 100,000-step explicit reference with a constant volume flow.
    wind, column, initial = 2., .003, [1.2, 4.]
    inventory, flux = valley(initial,wind,column,1e6)
    air, settled, exported = *initial, 0.
    u = .7+.35*abs(wind)
    dt = DT/100000
    for _ in range(100000):
        out = dt*u/72.*air
        sink = dt*.001/8.*air
        air += dt*column*30.*u-out-sink
        settled += sink
        exported += out
    maximum = max(abs(a-b) for a,b in zip([*inventory,flux[1]],[air,settled,exported]))
    require(maximum<3e-6,"Independent basin ODE")
    return maximum


def scarcity(native):
    # 1 m2 stationary donor makes both real local solvers compete; this is a
    # manufactured test of the booking operator, independent of Ferrum's area.
    class TinyParent:
        area = 1.
        initial = array("d",[0.]*12)
        initial[7] = .001
        count, inlet, outlet, rings = 12,0,0,1
        capture, parent_height = 1.,10.
        road = native.road
        def wind(self, state):
            require(state[7]>=0., "Scarce parent became negative")
            return 2.
        def step(self, state, start):
            pass
    sim = Coupled(TinyParent())
    stock = sim.state["parent"][7]
    demand = [sim.local(d,0,2.,stock,1e10)[1][0] for d in sim.state["domains"]]
    require(min(demand)>stock, "Scarcity not exercised")
    sim.step()
    used = [d["flux"][0] for d in sim.state["domains"]]
    error = max(abs(u-stock*q/math.fsum(demand)) for u,q in zip(used,demand))
    require(error<1e-15 and abs(math.fsum(used)-stock)<1e-15, "Scarce donor allocation")
    return {"available_kg":stock,"requested_kg":demand,"granted_kg":used,"max_error_kg":error}


def terrain(native):
    # Direct normal-incidence factor, using the globe's astronomical clock.
    values = [native.terrain_incidence(1.,(i+.5)/96.) for i in range(96)]
    flat, road, east, west = [[v[i] for v in values] for i in range(2,6)]
    require(max(flat)>.999 and max(east)>.99 and max(west)>.99 and min(flat)==0., "Unresolved solar rotation")
    require(max(abs(a-b) for a,b in zip(east,west))>.4, "Slope/aspect forcing unresolved")
    require(abs(sum(east)-sum(west))<1e-10, "Aspect symmetry failed")
    slope_d = [native.terrain_incidence(dx,0.)[:2] for dx in (.25,1.,4.)]
    return {"stencil_halfwidth_m":[.25,1.,4.],"road_east_north_grade":slope_d,
            "samples_per_rotation":len(values),"mean_flat":statistics.mean(flat),
            "mean_road":statistics.mean(road),"max_road_flat_difference":max(abs(a-b) for a,b in zip(flat,road)),
            "max_opposite_synthetic_slope_difference":max(abs(a-b) for a,b in zip(east,west))}


def sensitivity(library):
    binary = library.with_name("redbank_sensitivity"+(".exe" if sys.platform=="win32" else ""))
    values = list(csv.DictReader(io.StringIO(subprocess.check_output([binary],text=True))))
    require(len(values)==18,"Missing profile cases")
    amounts = [float(r["imported_kg"]) for r in values]
    require(all(float(r["exported_kg"])>v for r,v in zip(values,amounts)), "Road changed flux sign")
    return {"profiles":sorted({r["profile"] for r in values}),"scenarios":len(values),
            "min_import_kg":min(amounts),"max_import_kg":max(amounts),"max_min_ratio":max(amounts)/min(amounts)}


def corruption(model, root):
    ref = deepcopy(model.state)
    mutations = {"schema":lambda v:v.update(schema=4),
                 "body":lambda v:v.update(body=2),
                 "config":lambda v:v.update(config="future"),
                 "duplicate_domain":lambda v:v["domains"][1].update(id="redbank"),
                 "invalid_timestamp":lambda v:v["domains"][0].update(tick=v["tick"]-1),
                 "invalid_parent":lambda v:v["parent"].__setitem__(0,-1.),
                 "negative_stock":lambda v:v["domains"][0]["stock"].__setitem__(0,-1.),
                 "ledger":lambda v:v["ledger"][0].__setitem__(0,v["ledger"][0][0]+1.),
                 "nonfinite":lambda v:v["domains"][0]["stock"].__setitem__(0,float("nan")),
                 "invalid_roundoff":lambda v:v["roundoff_kg"].__setitem__(0,100.),
                 "wrong_size":lambda v:v["parent"].pop(),
                 "wrong_quantity":lambda v:v["domains"][1]["stock"].__setitem__(0,1e3)}
    for label, mutate in mutations.items():
        candidate = deepcopy(ref)
        mutate(candidate)
        try:
            model.restore(candidate)
        except ValueError:
            pass
        else:
            raise AssertionError("Accepted corrupt " + label)
        require(model.state==ref,"Failed restore mutated live state")
    for raw in (encode(ref)[:-15],encode(ref).replace(b'"sha256":"',b'"sha256":"X',1)):
        try:
            decode(raw,model)
        except ValueError:
            continue
        raise AssertionError("Invalid disk record accepted")
    write(root,model)
    # A temp file from an interrupted write is never a committed generation.
    (root/"interrupted.tmp").write_bytes(encode(ref)[:38])
    model.step()
    bad = write(root,model)
    bad.write_bytes(bad.read_bytes()[:175])
    require(recover(root,model)==ref["tick"] and model.state==ref,"Older generation fallback failed")
    return [*mutations,"truncation","checksum","interrupted_write","older_slot"]


def old_regression(native, library, tmp):
    binary = library.with_name("redbank_old"+(".exe" if sys.platform=="win32" else ""))
    rows = subprocess.check_output([binary],text=True).splitlines()
    require(len(rows)==13,"Legacy 12-case matrix")
    results = {}
    for name, frac in (("gain",1.),("loss",.01)):
        prefix = tmp/name
        for mode in ("write","resume"):
            subprocess.run([binary,mode,name,prefix],check=True,stdout=subprocess.PIPE)
        require(prefix.with_suffix(".write").read_bytes()==prefix.with_suffix(".resume").read_bytes(),
                "Legacy fresh process mismatch")
        m = Coupled(native,"legacy-fraction-"+format(frac,"g"))
        migrate_redbank1(prefix.with_suffix(".checkpoint"),m)
        require(m.state["tick"]==37 and not m.state["domains"][1]["active"],"Legacy tick or ID")
        while m.state["tick"]<72:
            m.step()
        # Older probe books two separate parent cells at rings=12. This is also
        # a comparison against the legacy algorithm after moving to the new journal.
        lines = prefix.with_suffix(".write").read_text().split()
        old = [float(x) for x in lines[5:]]
        new = m.state["parent"] + m.state["domains"][0]["stock"]
        maxerr = max(abs(a-b) for a,b in zip(new,old))
        ledger_err = max(abs(a-float(b)) for a,b in zip(m.state["domains"][0]["flux"],lines[3:5]))
        require(maxerr==0 and ledger_err==0, "Legacy migration continuation changed")
        results[name] = {"max_state_difference":maxerr,"max_flux_difference_kg":ledger_err}
    return results


def digest(model):
    return hashlib.sha256(encode(model.state)).hexdigest()


def run(library, tmp):
    independent = analytic()
    report = {"schema":1, "configuration":"terrain-exp3-v1", "time_step_seconds":DT,
              "basin_independent_ode_max_error_kg":independent,"cases":[]}
    for rings in (6,11,12,24):
        native = Native(library,rings)
        try:
            model = Coupled(native)
            residual,peak,times = simulate(model,72)
            d0,d1 = model.state["domains"]
            require(d0["flux"][1]>d0["flux"][0] and d1["flux"][0]>d1["flux"][1],
                    "Expected exporter road and importing basin")
            require(model.native.inlet==model.native.outlet if rings%2 else
                    model.native.inlet!=model.native.outlet, "Wrong parent ownership")
            require(abs(residual)/320.<1e-9, "Coupling/initial road stock exceeds 1e-9")
            require(max(abs(math.fsum(d["stock"])-(initial+d["flux"][0]-d["flux"][1]))
                        for d,initial in zip((d0,d1),(320.,0.)))<1e-9,"Local closure")
            concentration = d1["stock"][0]/(72*30*8)
            beta = 430.*concentration
            report["cases"].append(dict(rings=rings,cells=native.count//12,
                inlet=native.inlet,outlet=native.outlet,terrain_equivalent_m=native.terrain_m,
                capture=native.capture,road_import_kg=d0["flux"][0], road_export_kg=d0["flux"][1],
                basin_import_kg=d1["flux"][0], basin_export_kg=d1["flux"][1],
                basin_air_kg=d1["stock"][0],basin_deposit_kg=d1["stock"][1],
                basin_concentration_kg_m3=concentration,basin_extinction_m_inv=beta,
                basin_72m_direct_transmission=math.exp(-72.*beta),
                basin_uniform_medium_5pct_range_m=-math.log(.05)/beta,
                combined_rounding_residual_kg=residual, max_tick_residual_kg=peak,
                parent_sub_ulp_kg=model.state["roundoff_kg"],
                tick_median_us=statistics.median(times),tick_p95_us=sorted(times)[math.ceil(.95*len(times))-1],
                encoded_bytes=len(encode(model.state)),final_sha256=digest(model)))
            if rings==6:
                ablation = Coupled(native,"terrain-exp3-uncorrected-v1")
                raw_residual, raw_peak, _ = simulate(ablation,72)
                report["coarse_roundoff_ablation"] = {"uncorrected_residual_kg":raw_residual,
                                                     "uncorrected_peak_tick_kg":raw_peak,
                                                     "compensated_residual_kg":residual}
            if rings==12:
                report["scarcity"] = scarcity(native)
                report["terrain_incidence"] = terrain(native)
                report["existing_capture_sensitivity"] = sensitivity(library)
                report["legacy"] = old_regression(native,library,tmp)
                # Slow drift in carried mass and trapping is the question for this longer run.
                extended = Coupled(native)
                long_residual, long_peak, _ = simulate(extended,4096)
                err = max(abs(math.fsum(d["stock"])-(initial+d["flux"][0]-d["flux"][1]))
                          for d,initial in zip(extended.state["domains"],(320.,0.)))
                require(err/320. < 1e-9 and abs(long_residual)/320. < 1e-9,"Long-duration stock drift")
                report["extended"] = {"completed_ticks":4096,"elapsed_s":4096*DT,
                    "local_closure_kg":err,"combined_exchange_residual_kg":long_residual,
                    "peak_tick_residual_kg":long_peak,"last_parent_roundoff_kg":extended.state["roundoff_kg"],
                    "road_import_export_kg":extended.state["domains"][0]["flux"],
                    "basin_import_export_kg":extended.state["domains"][1]["flux"]}
                pre = Coupled(native)
                simulate(pre,37)
                journal_dir = tmp/"replay"
                write(journal_dir,pre)
                child = subprocess.check_output([sys.executable,__file__,"--child",str(library),
                                                str(journal_dir)],text=True).strip()
                require(child==digest(model),"New journal fresh-process mismatch")
                report["fresh_process_sha256"] = child
                report["rejected_or_recovered"] = corruption(pre,tmp/"corrupt")
        finally:
            native.close()
    return report


def main():
    if len(sys.argv)>1 and sys.argv[1]=="--child":
        native = Native(sys.argv[2],12)
        try:
            model = Coupled(native)
            require(recover(sys.argv[3],model)==37,"Wrong checkpoint")
            simulate(model,72)
            print(digest(model))
        finally:
            native.close()
        return
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--library",type=Path,help="Previously built regional library")
    parser.add_argument("--output",type=Path,required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        if args.library is None:
            # Windows releases the temporary DLL when its verifier process exits.
            lib = build(tmp/"bin")
            subprocess.run([sys.executable,__file__,"--library",str(lib),"--output",str(args.output.resolve())],check=True)
            return
        result = run(args.library.resolve(),tmp)
        args.output.parent.mkdir(exist_ok=True,parents=True)
        args.output.write_text(json.dumps(result,indent=2,allow_nan=False)+"\n", encoding="utf8")


if __name__=="__main__":
    main()
