"""Replay bounded Phase II gates and record the exact local inputs, outputs and exclusions."""
import argparse
import concurrent.futures
from dataclasses import dataclass
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import signal
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent
ROOT = TOOLS.parents[1]
EVIDENCE = ROOT / "Docs/EnvironmentValidation"


@dataclass(frozen=True)
class Gate:
    name: str
    tier: str
    limit: int
    tool: str
    script: str
    args: tuple = ()
    outputs: tuple = ()
    compiler: str = "none"


# {out} always means this gate's fresh result directory.
GATES = [
    Gate("replay-driver","quick",45,"py","PhaseII/test_runner.py"),
    Gate("acceptance-driver","quick",60,"py","WindowsAcceptanceTest.py"),
    Gate("atlas-schema","quick",60,"node","Observatory/validate.cjs"),
    Gate("atlas-view","quick",60,"node","Observatory/view.test.cjs"),
    Gate("atlas-energy","quick",60,"node","Observatory/budgets.test.cjs"),
    Gate("atlas-local","quick",60,"node","Observatory/regional.test.cjs"),
    Gate("transport-records","quick",90,"py","run_phase2_transport.py",
         ("{evidence}/PhaseIITransport","--check-only")),
    Gate("checkpoint","quick",180,"py","Checkpoint/run.py",compiler="gnu"),
    Gate("thin-air","quick",180,"py","ThinAirStress.py",("{out}",),
         ("thin_air_columns.csv","thin_air_replay.txt"),"gnu"),
    Gate("atlas-grid","quick",180,"py","check_atlas_grid.py",compiler="gnu"),
    Gate("minerals","quick",360,"py","LayeredMineral/run.py",("{out}",),
         ("global.csv","regional.csv","verification.csv","archive.json"),"either"),
    Gate("regional","quick",360,"py","RegionalDomains/run.py",("--output","{out}/regional.json"),
         ("regional.json",),"either"),
    Gate("explorer","quick",420,"py","Explorer/run.py",("{out}",),
         ("frames.csv","legs.csv","forcing.csv","tiles.csv"),"gnu"),
    Gate("regional-native","full",420,"py","RegionalDomains/native_parity.py",("--output","{out}/parity.json"),
         ("parity.json",),"either"),
    Gate("atlas-export","full",420,"py","Observatory/export.py",("{out}/recording.json",),
         ("recording.json",),"gnu"),
    Gate("cost","full",360,"py","phase_ii_cost.py",("{out}/cost.csv",),("cost.csv",),"gnu"),
    Gate("climate","full",2400,"py","PhaseIIClimate.py",("{out}","--jobs","2"),
         ("climate.csv","energy.csv","ferrum.csv","harmonic.csv"),"gnu"),
    Gate("transport","full",3600,"py","run_phase2_transport.py",
         ("{out}","--compiler","{cxx}"),("transport.csv","remap.csv","native_remap.csv","layer_transport.csv"),"either"),
    Gate("reference-rotation","full",4200,"py","run.py",("{out}","--rotations","1"),
         ("summary.csv","refinement.csv","spatial.csv","redbank_replay.csv"),"gnu"),
    Gate("century","slow",3600,"py","PhaseIICentury.py",("{out}","--jobs","2"),
         ("century.csv","century_comparison.csv"),"gnu"),
    Gate("thermal-memory","slow",3600,"py","PhaseIIClimate.py",("{out}","--jobs","2","--slow-memory"),
         ("thermal_memory.csv",),"gnu"),
]


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda:stream.read(1024*1024),b""):
            digest.update(chunk)
    return digest.hexdigest()


def fingerprint(directory):
    directories = [ROOT/"Source/StarProject", ROOT/"Playtests/MissionGuidance/Source/StarProject",
                   TOOLS,ROOT/"Preview/Observatory"]
    extensions = {".h",".inl",".cpp",".py",".js",".cjs",".json",".csv",".html",".patch"}
    inputs = {p for folder in directories for p in folder.rglob("*") if p.is_file() and
              p.suffix.lower() in extensions and "__pycache__" not in p.parts}
    inputs.update((EVIDENCE/"PhaseIITransport").glob("*.csv"))
    for name in ("PhaseIIClimate/energy.csv","day_night_heat.csv","century_replay.csv","dust_advection.csv","tilted_heat.csv",
                 "FaceQuadrature/transport.csv","zonal_transport.csv","regional_domains_phase2.json"):
        p = EVIDENCE/name
        if p.is_file():
            inputs.add(p)
    records = {p.relative_to(ROOT).as_posix():sha(p) for p in inputs}
    records = dict(sorted(records.items()))
    digest = hashlib.sha256()
    for name,value in records.items():
        digest.update(name.encode("utf8")+b"\0"+bytes.fromhex(value))
    write_summary(directory/"inputs.json",records)
    return {"algorithm":"sha256(path + NUL + binary SHA-256), sorted by POSIX relative path",
            "manifest":"inputs.json","files":len(records),"sha256":digest.hexdigest()}


def banner(args, env=None):
    try:
        result = subprocess.run(args,cwd=ROOT,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                                timeout=15,text=True,errors="replace")
        return next((line.strip() for line in result.stdout.splitlines() if line.strip()),None)
    except (OSError,subprocess.TimeoutExpired):
        return None


def compiler_path(name):
    return shutil.which(str(name)) if name else None


def compilers(preferred):
    selected = compiler_path(preferred) if preferred else None
    if preferred and not selected:
        return None,None
    gnu = next((p for name in ("g++","c++","clang++",r"C:\msys64\ucrt64\bin\g++.exe")
                if (p:=compiler_path(name))),None)
    if selected:
        msvc = Path(selected).stem.lower() in {"cl","clang-cl"}
        return selected,(gnu if msvc else selected)
    default = gnu or compiler_path("cl")
    return default,gnu


def environment(compiler):
    env = os.environ.copy()
    env.update(PYTHONDONTWRITEBYTECODE="1",PYTHONUNBUFFERED="1",PYTHONOPTIMIZE="0")
    if compiler:
        env["CXX"]=compiler
        env["PATH"]=str(Path(compiler).parent)+os.pathsep+env.get("PATH","")
    return env


class WindowsJob:
    """Attach the just-started gate so its compiler and simulation children share a killable job."""
    def __init__(self, process):
        import ctypes as ct
        from ctypes import wintypes as wt
        self.api=ct.WinDLL("kernel32",use_last_error=True)
        self.api.CreateJobObjectW.argtypes=[ct.c_void_p,wt.LPCWSTR]
        self.api.CreateJobObjectW.restype=wt.HANDLE
        self.api.AssignProcessToJobObject.argtypes=[wt.HANDLE,wt.HANDLE]
        self.api.AssignProcessToJobObject.restype=wt.BOOL
        self.api.TerminateJobObject.argtypes=[wt.HANDLE,wt.UINT]
        self.api.TerminateJobObject.restype=wt.BOOL
        self.api.CloseHandle.argtypes=[wt.HANDLE]
        self.api.CloseHandle.restype=wt.BOOL
        self.handle=self.api.CreateJobObjectW(None,None)
        if not self.handle:
            raise ct.WinError(ct.get_last_error())
        if not self.api.AssignProcessToJobObject(self.handle,int(process._handle)):
            error=ct.get_last_error()
            self.close()
            raise ct.WinError(error)

    def stop(self):
        if not self.api.TerminateJobObject(self.handle,1):
            import ctypes as ct
            raise ct.WinError(ct.get_last_error())

    def close(self):
        self.api.CloseHandle(self.handle)


def execute(command, directory, log, env, timeout):
    """Return exit status or None on timeout; terminate the process group/tree on expiry."""
    with log.open("wb") as log_file:
        popen_args = ({"creationflags":subprocess.CREATE_NEW_PROCESS_GROUP}
                      if os.name=="nt" else {"start_new_session":True})
        if os.name=="nt":
            # Wait for job assignment before the gate can start its first compiler or worker.
            launcher=("import subprocess,sys; "
                      "sys.exit(subprocess.call(sys.argv[1:],stdin=subprocess.DEVNULL) "
                      "if sys.stdin.buffer.read(1)==b'G' else 125)")
            command=[sys.executable,"-c",launcher,*command]
        process = subprocess.Popen(command, cwd=directory, env=env,
                                   stdin=subprocess.PIPE if os.name=="nt" else subprocess.DEVNULL,
                                   stdout=log_file, stderr=subprocess.STDOUT, **popen_args)
        job=None
        if os.name=="nt":
            try:
                job=WindowsJob(process)
                process.stdin.write(b"G")
                process.stdin.close()
            except OSError:
                process.kill()
                process.wait(timeout=30)
                raise
        try:
            return process.wait(timeout=timeout)
        except (subprocess.TimeoutExpired, KeyboardInterrupt) as exc:
            if job is not None:
                job.stop()
            else:
                try:
                    os.killpg(process.pid,signal.SIGKILL)
                except ProcessLookupError:
                    pass
            if process.poll() is None:
                process.kill()
            process.wait(timeout=30)
            if isinstance(exc,KeyboardInterrupt):
                raise
            return None
        finally:
            if job is not None:
                job.close()


def run_gate(gate,directory,chosen,gnu,node,timeout=None):
    dest=directory/gate.name
    dest.mkdir()
    script=TOOLS/gate.script
    compiler = gnu if gate.compiler=="gnu" else chosen if gate.compiler=="either" else None
    limit = min(gate.limit,timeout) if timeout else gate.limit
    entry = {"gate":gate.name,"tier":gate.tier,"entry":"Tools/WeatherValidation/"+gate.script,
             "timeout_s":limit,"arguments":list(gate.args),"compiler":Path(compiler).name if compiler else None}
    executable = sys.executable if gate.tool=="py" else node
    if not script.is_file() or not executable or (gate.compiler!="none" and not compiler):
        missing = ("entry point" if not script.is_file() else gate.tool if not executable else
                   "GNU-compatible C++20 compiler" if gate.compiler=="gnu" else "C++20 compiler")
        return {**entry,"status":"BLOCKED","reason":"Missing "+missing}
    args = [value.format(out=str(dest),evidence=str(EVIDENCE),cxx=compiler or "") for value in gate.args]
    log=dest/"gate.log"
    started=time.monotonic()
    try:
        code=execute([executable,str(script),*args],dest,log,environment(compiler),limit)
    except OSError as exc:
        return {**entry,"status":"BLOCKED","reason":type(exc).__name__}
    entry.update(seconds=round(time.monotonic()-started,3),exit_code=code,log=gate.name+"/gate.log")
    if code is None:
        return {**entry,"status":"FAIL","reason":"Exceeded bounded gate timeout"}
    if code!=0:
        return {**entry,"status":"FAIL","reason":"Driver returned nonzero exit"}
    if any(not (dest/p).is_file() or not (dest/p).stat().st_size for p in gate.outputs):
        return {**entry,"status":"FAIL","reason":"Expected nonempty output missing"}
    artifacts=[p for p in sorted(dest.rglob("*")) if p.is_file() and p!=log]
    return {**entry,"status":"PASS","outputs":[{"path":p.relative_to(directory).as_posix(),"bytes":p.stat().st_size,
                                               "sha256":sha(p)} for p in artifacts]}


def write_summary(path,value):
    path.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w",encoding="utf8",dir=path.parent,delete=False) as stream:
        json.dump(value,stream,indent=2,allow_nan=False)
        stream.write("\n")
        temporary=Path(stream.name)
    os.replace(temporary,path)


def main():
    names=[g.name for g in GATES]
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output",type=Path,help="Parent directory for independent immutable run folders")
    parser.add_argument("--suite",choices=("none","quick","full"),default="quick")
    parser.add_argument("--gate",action="append",default=[],choices=names,help="Add a named gate (repeatable)")
    parser.add_argument("--slow",action="store_true",help="Add both long-duration scientific gates")
    parser.add_argument("--jobs",type=int,choices=range(1,5),default=2)
    parser.add_argument("--timeout-s",type=float,help="Cap every selected gate at this many seconds")
    parser.add_argument("--compiler",help="Preferred compiler. CXX is used if omitted.")
    args=parser.parse_args()
    if args.timeout_s is not None and not 0<args.timeout_s<=86400:
        parser.error("--timeout-s must be positive and at most 86400 seconds")
    tiers={"none":set(),"quick":{"quick"},"full":{"quick","full"}}[args.suite]
    if args.slow:
        tiers.add("slow")
    selected={g.name for g in GATES if g.tier in tiers}|set(args.gate)
    if not selected:
        parser.error("Select a suite or at least one gate")
    output=args.output.resolve()
    if any(output==p or p in output.parents for p in
           (TOOLS,ROOT/"Source",ROOT/"Playtests",ROOT/"Preview",EVIDENCE)):
        parser.error("Choose a result directory outside versioned input trees")
    output.mkdir(exist_ok=True,parents=True)
    started=datetime.now(timezone.utc)
    directory=Path(tempfile.mkdtemp(prefix=started.strftime("replay-%Y%m%dT%H%M%SZ-"),dir=output))
    chosen,gnu=compilers(args.compiler or os.environ.get("CXX"))
    node=shutil.which("node")
    def info(p):
        if not p:
            return None
        cmd=[p] if Path(p).stem.lower() in ("cl","clang-cl") else [p,"--version"]
        return {"executable":Path(p).name,"version":banner(cmd,environment(p))}
    revision=banner(["git","rev-parse","--verify","HEAD"])
    if not revision or len(revision)!=40 or any(c not in "0123456789abcdef" for c in revision):
        revision=None
    report={"schema":"star.phase2.replay/1","suite":args.suite,"extra_gates":args.gate,"slow":args.slow,
            "started_utc":started.isoformat(),"python":platform.python_version(),"os":platform.system(),
            "architecture":platform.machine(),"node":banner([node,"--version"]) if node else None,
            "cxx":info(chosen),"gnu_cxx":info(gnu),"local_git_head":revision,"working_inputs":fingerprint(directory),
            "parallel_gates":args.jobs}
    pending={g.name:{"gate":g.name,"tier":g.tier,"status":"NOT RUN",
                     "reason":"Outside selected gates"} for g in GATES}
    native = {"gate":"native-unreal","tier":"external","status":"NOT RUN",
              "reason":"Separate UE 5.8.4 native build, package, gameplay and restart acceptance",
              "entry":"Tools/WeatherValidation/WindowsAcceptance.py"}
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures={pool.submit(run_gate,g,directory,chosen,gnu,node,args.timeout_s):g for g in GATES if g.name in selected}
        for future in concurrent.futures.as_completed(futures):
            g=futures[future]
            try:
                pending[g.name]=future.result()
            except Exception as exc:
                pending[g.name]={"gate":g.name,"status":"FAIL","reason":"Runner error: "+type(exc).__name__}
            print(g.name,pending[g.name]["status"],flush=True)
    visual={"gate":"visual-composition","tier":"external","status":"NOT RUN",
            "reason":"Requires the pinned PR #10 visual checkout and hydrated binary materials",
            "entry":"Tools/WeatherValidation/MeridianVisuals/Prepare.py"}
    report["gates"]=[*pending.values(),native,visual]
    report["completed_utc"]=datetime.now(timezone.utc).isoformat()
    report["selected_pass"]=all(pending[name]["status"]=="PASS" for name in selected)
    write_summary(directory/"summary.json",report)
    print(directory/"summary.json",flush=True)
    return 0 if report["selected_pass"] else 1


if __name__=="__main__":
    raise SystemExit(main())
