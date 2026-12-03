"""Compare the game-source native exchange API with the independent host model on real Ferrum."""
from array import array
from copy import deepcopy
import argparse
import ctypes as ct
import json
import math
import os
from pathlib import Path
import random
import subprocess
import tempfile
import sys

from coupling import Coupled, DT, require
from native import HERE, Native, build, load_library
from run import schedule


class Cell(ct.Structure):
    _fields_ = [(k,ct.c_double) for k in ("column","area","carry")]


class Face(ct.Structure):
    _fields_ = [(k,ct.c_uint32) for k in ("domain","face","cell")] + [("demand",ct.c_double)]


class Flux(ct.Structure):
    _fields_ = [(k,ct.c_double) for k in ("imp","exp")]


class Result(ct.Structure):
    _fields_ = [(k,ct.c_double) for k in ("column","carry","imp","exp")]


def load_api(directory):
    win = os.name=="nt"
    library = directory/("exchange.dll" if win else "exchange.so")
    compiler = os.environ.get("CXX", "cl" if win else "c++")
    include = HERE.parents[2]/"Source/StarProject"
    if Path(compiler).name.lower() in ("cl","cl.exe"):
        args = ["/nologo","/std:c++20","/EHsc","/O2","/LD","/I"+str(include),
                HERE/"NativeExchangeProbe.cpp","/Fe:"+str(library)]
    else:
        args = ["-std=c++20","-O2","-shared","-fPIC","-I",include,
                HERE/"NativeExchangeProbe.cpp","-o",library]
    subprocess.run([compiler,*args],cwd=directory,check=True)
    api = load_library(library)
    params = [ct.POINTER(Cell),ct.c_uint,ct.POINTER(Face),ct.c_uint,ct.POINTER(ct.c_double)]
    api.plan_faces.argtypes=params
    api.book_faces.argtypes=params+[ct.POINTER(Flux),ct.POINTER(Result)]
    api.benchmark_faces.argtypes=[ct.POINTER(ct.c_double)]
    return api


def plan(api, cells, faces):
    grants = (ct.c_double*len(faces))()
    require(api.plan_faces(cells,len(cells),faces,len(faces),grants),"Native reservation")
    return grants


def book(api, cells, faces, grants, actual):
    results = (Result*len(cells))()
    require(api.book_faces(cells,len(cells),faces,len(faces),grants,actual,results),"Native booking")
    return results


def native_step(api, model):
    state = model.state
    parent = array("d",state["parent"])
    columns = [parent[12*c+7] for c in model.cells]
    cells = (Cell*len(columns))(*[Cell(q,model.native.area,r) for q,r in zip(columns,state["roundoff_kg"])])
    staged = deepcopy(state["domains"])
    wind = model.native.wind(parent)
    start = state["tick"]*DT
    ids = [i for i,d in enumerate(staged) if d["active"]]
    faces, trials = [], []
    for i in ids:
        d = staged[i]
        src,dst = [model.cells.index(c) for c in model.faces[d["id"]]]
        trial = model.local(d,start,wind,columns[src],1e300)
        trials.append(trial)
        faces.extend([Face(i,0,src,trial[1][0]),Face(i,1,dst,0.)])
    faces = (Face*len(faces))(*faces)
    grants = plan(api,cells,faces)
    fluxes = []
    for k,i in enumerate(ids):
        d = staged[i]
        after,(imp,exp) = trials[k]
        if imp>grants[2*k]:
            q = columns[faces[2*k].cell]
            after,(imp,exp) = model.local(d,start,wind,q,grants[2*k])
        fluxes.extend((Flux(imp,0.),Flux(0.,exp)))
        d["stock"] = after
        d["flux"] = [d["flux"][0]+imp,d["flux"][1]+exp]
    actual = (Flux*len(fluxes))(*fluxes)
    results = book(api,cells,faces,grants,actual)
    for i,c in enumerate(model.cells):
        parent[12*c+7] = results[i].column
    model.native.step(parent,start)
    for d in staged:
        d["tick"]+=1
    candidate = {**state, "tick":state["tick"]+1,"domains":staged,"parent":list(parent),
                 "roundoff_kg":[r.carry for r in results],
                 "ledger":[[old[0]+r.imp,old[1]+r.exp] for old,r in zip(state["ledger"],results)]}
    model.restore(candidate)


def test_api(api):
    # Manufactured multi-face domains, competing scarce donors, zero demand and wide dynamic range.
    rng = random.Random(8145)
    max_share = 0.
    for case in range(1000):
        count = 1+case%12
        cells = (Cell*1)(Cell(rng.uniform(.001,3.),1.,0.))
        values = [10.**rng.uniform(-6,3) for _ in range(count)]
        faces = (Face*count)(*[Face(i//3,i%3,0,x) for i,x in enumerate(values)])
        grants = plan(api,cells,faces)
        target = min(1.,cells[0].column/math.fsum(values))
        max_share = max(max_share,*[abs(g-x*target) for g,x in zip(grants,values)])
        # Model consumes all granted mass and some faces also release stored stock.
        actual = (Flux*count)(*[Flux(g,rng.uniform(0,.0001)) for g in grants])
        row = book(api,cells,faces,grants,actual)[0]
        require(abs((row.column+row.carry)-(cells[0].column+math.fsum(f.exp-f.imp for f in actual)))<2e-14,
                "Manufactured closed inventory")
    cells = (Cell*1)(Cell(1.,1.,0.))
    faces = (Face*2)(Face(0,0,0,.4),Face(0,1,0,.2))
    grants = plan(api,cells,faces)
    actual = (Flux*2)(Flux(.4,.1),Flux(.3,0.))
    output = (Result*1)(Result(11.,12.,13.,14.))
    sentinel = bytes(output)
    require(not api.book_faces(cells,1,faces,2,grants,actual,output) and bytes(output)==sentinel,
            "Non-atomic invalid import rejection")
    for bad in [Face(0,0,0,.2),Face(1,0,2,.2),Face(1,0,0,float("nan"))]:
        faces[1] = bad
        old = bytes(grants)
        require(not api.plan_faces(cells,1,faces,2,grants) and bytes(grants)==old,"Bad face accepted")
    timings = (ct.c_double*3)()
    require(api.benchmark_faces(timings),"Benchmark failure")
    return {"manufactured_cases":1000,"worst_absolute_share_error_kg":max_share,
            "benchmark_cells":32,"benchmark_faces":128,"reserve_and_book_median_ns":timings[0],
            "reserve_and_book_p95_ns":timings[1],"scratch_bytes":int(timings[2])}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--library",type=Path,help="Reuse the compiled regional weather bridge")
    parser.add_argument("--worker",type=Path,help=argparse.SUPPRESS)
    parser.add_argument("--output",type=Path,required=True)
    args=parser.parse_args()
    if args.worker is None:
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            library = args.library.resolve() if args.library else build(root)
            subprocess.run([sys.executable,__file__,"--worker",str(root),"--library",str(library),
                            "--output",str(args.output.resolve())],check=True)
    else:
        library = args.library.resolve()
        api = load_api(args.worker)
        result = test_api(api)
        result["parity"] = []
        for rings in (6,11,12,24):
            native=Native(library,rings)
            try:
                reference, live = Coupled(native),Coupled(native)
                count = 1024 if rings==12 else 72
                for _ in range(count):
                    schedule(reference)
                    schedule(live)
                    reference.step()
                    native_step(api,live)
                a,b=reference.state,live.state
                scaled_err = max(abs(x-y)/max(1.,abs(x),abs(y)) for x,y in zip(a["parent"],b["parent"]))
                stock_err=max(abs(x-y) for d,e in zip(a["domains"],b["domains"]) for x,y in zip(d["stock"],e["stock"]))
                carry_err=max(abs(x-y) for x,y in zip(a["roundoff_kg"],b["roundoff_kg"]))
                ledger_err=max(abs(x-y) for d,e in zip(a["ledger"],b["ledger"]) for x,y in zip(d,e))
                require(scaled_err<=1e-14 and stock_err<=1e-11 and carry_err<=1e-10 and ledger_err<=1e-11,
                        "Independent model parity")
                result["parity"].append(dict(rings=rings,steps=count,parent_scaled_max_error=scaled_err,
                                             local_stock_max_error_kg=stock_err,carry_max_error_kg=carry_err,
                                             ledger_max_error_kg=ledger_err,exact_state=a==b))
            finally:
                native.close()
        args.output.parent.mkdir(parents=True,exist_ok=True)
        args.output.write_text(json.dumps(result,indent=2)+"\n",encoding="utf8")


if __name__=="__main__":
    main()
