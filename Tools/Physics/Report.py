"""Summarize a completed Run.py physics directory, optionally two real-time dock runs."""
from pathlib import Path
import argparse
import csv
import json
from itertools import islice
from statistics import median
from math import ceil

def read_rows(path):
    with path.open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))

def summarize(rows, column):
    values = sorted(float(r[column]) for r in rows)
    return dict(samples=len(values), median=median(values), p95=values[ceil(.95*len(values))-1], peak=max(values))

def graph(data, out):
    series = [
        ("acceleration_ms2", "Acceleration", "m/s²", "#006968"),
        ("to_205_s", "Time to 205 m/s", "s", "#1d4f99"),
        ("from_350_m", "Stop from 350 m/s", "m", "#a44214")
    ]
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1080 398" width="1080" height="398">',
        '<rect width="1080" height="398" fill="#f5f8fc"/>',
        '<style>text{font:14px Segoe UI,sans-serif;fill:#172a3c}.head{font-size:23px;font-weight:600}.cap{font-size:17px;font-weight:600}</style>',
        '<text x="34" y="40" class="head">Meridian  /  Flight response at four payloads</text>',
        '<text x="34" y="67">Vacuum  ·  gravity removed  ·  assisted boost and counter-thrust  ·  120 Hz  ·  dry mass 6,000 kg</text>']
    for i,(column,title,unit,color) in enumerate(series):
        x = 38+350*i
        values = [float(r[column]) for r in data]
        lo,hi = min(values),max(values)
        span = max(hi-lo, .001)
        coords = [(x+15+257*float(r["payload_kg"])/750, 282-(value-lo)*133/span) for r,value in zip(data,values)]
        svg.append(f'<text x="{x}" y="110" class="cap">{title}  ({unit})</text>')
        for px,py in coords:
            svg.append(f'<path d="M{px} 136V307" stroke="#d3dee6"/>')
        points = " ".join(f"{px},{py}" for px,py in coords)
        svg.append(f'<polyline fill="none" stroke="{color}" stroke-width="3" points="{points}"/>')
        for n,((px,py),value,row) in enumerate(zip(coords,values,data)):
            svg.append(f'<circle cx="{px}" cy="{py}" r="5" fill="{color}"/>')
            dy = 25 if (n==1 and i==0) or (n==0 and i!=0) else -13
            svg.append(f'<text x="{px}" y="{py+dy}" text-anchor="middle">{value:.3f}</text>')
            svg.append(f'<text x="{px}" y="{334 if n!=1 else 348}" text-anchor="middle">{float(row["payload_kg"]):g}</text>')
        svg.append(f'<text x="{x+145}" y="374" text-anchor="middle">Cargo on board (kg)</text>')
    out.write_text("\n".join(svg+["</svg>"]),encoding="utf-8")

def report(folder):
    evidence = json.loads((folder/"result.json").read_text(encoding="utf-8"))
    for test in ("PlanetEnvironment","LoadResponse","MovingFrames"):
        if "StarProject.Physics."+test not in evidence["passed"]:
            raise ValueError(f"{test} has no successful assertion record")
    load = read_rows(folder/"load.csv")
    ref = {r["payload_kg"]:r for r in load if r["fps"]=="120"}
    assert len(ref)==4 and len(load)==20
    graph(list(ref.values()),folder/"load.svg")
    frames = read_rows(folder/"frames.csv")
    planets = read_rows(folder/"planets.csv")
    assert len(planets)>=48 and sum(r["turn"]=="10" for r in frames)==5
    info = {"samples":len(planets), "legacy_delta_over_0.01_m_s":sum(
        any(abs(float(p[key])-float(p["limit_ms"]))>.01 for key in ("old_pilot_ms","old_coast_ms")) for p in planets)}
    for key in ("to_205_s","from_350_m"):
        info[key+"_max_fraction_error"] = max(abs(float(row[key])/float(ref[row["payload_kg"]][key])-1.) for row in load)
    for mode in ("transfer","supported","jump"):
        rows = [r for r in frames if r["case"]==mode]
        info[mode]={key:max(float(r[key]) for r in rows) for key in ("position_error_cm","velocity_error_cm_s")}
    return info

def profiler(path):
    # The engine appends metadata and repeats the header after the frame data.
    files = list((path.parent / "User-measure" / "Saved" / "Profiling" / "CSV").glob("*.csv"))
    if len(files) != 1:
        return {}
    columns = ("PhysicalUsedMB", "Exclusive/GameThread/Physics", "Exclusive/AllWorkers/Physics")
    csv.field_size_limit(8 * 1024 * 1024)
    with files[0].open(encoding="utf-8-sig", newline="") as f:
        reader = csv.DictReader(f)
        rows = list(islice(reader, 200, 2000))
    if len(rows) != 1800:
        raise ValueError("Incomplete UE profiler capture")
    return {name:summarize(rows,name) for name in columns if name in rows[0]}

def timing(path):
    rows = read_rows(path/"frames.csv")
    if not rows or "wall_ms" not in rows[0]:
        raise ValueError("Expected a rendered DockMeasure capture")
    options = json.loads((path/"args.json").read_text(encoding="utf-8"))
    if "-benchmark" in options or any(a.startswith("-fps=") for a in options):
        raise ValueError("Fixed rates cannot provide a real-time comparison")
    result = json.loads((path/"result.json").read_text(encoding="utf-8"))
    if not result["ok"] or "StarProject.Orbit.DockArrival" not in result["passed"]:
        raise ValueError("Incomplete route")
    return {name:{k:summarize([r for r in rows if name=="all" or r["step"]==name],k)
            for k in ("wall_ms","gpu_ms","local_mib")} for name in ["all"]+sorted({row["step"] for row in rows})}

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("physics", type=Path)
    parser.add_argument("--timing",nargs=2,type=Path,metavar=("BASELINE","CANDIDATE"))
    args=parser.parse_args()
    data=report(args.physics)
    if args.timing:
        data["real_time_dock"]={key:timing(p) for key,p in zip(("baseline","candidate"),args.timing)}
        data["ue_csv"]={key:profiler(p) for key,p in zip(("baseline","candidate"),args.timing)}
    output=args.physics/"measurements.json"
    output.write_text(json.dumps(data,indent=2),encoding="utf-8")
    print(output)
