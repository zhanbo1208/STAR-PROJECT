"""Run and audit the packaged StarProject client with isolated profiles."""
from pathlib import Path
import argparse
import csv
import json
import re
import subprocess
import uuid

CASES = {
    "core": "System.CoordinateFrames Atmosphere.HydrostaticColumn Terrain.MeshContact Logistics.CargoCapacity Logistics.SaveMigration Physics.PersonalGravity",
    "flight": "Flight.ThrustAndRollInertia Flight.SurfaceRoundTrip Flight.OpenHatchPassage Flight.CockpitMotion",
    "environment": "Physics.PlanetEnvironment",
    "planet": "Orbit.AtlasSystemFlight Flight.QuantumRoundTrip",
    "stations": "Orbit.AxialPassages Orbit.GinkgoOperations",
    "lift": "Orbit.ResidentialLift",
    "west": "Orbit.GinkgoRide",
    "dock": "Orbit.DockArrival",
    "measure": "Orbit.DockArrival",
    "berths": "Orbit.StationBerthing",
    "walk": "Orbit.StationCityWalk",
    "stable": "Orbit.HabitatStability",
    "turns": "Orbit.HabitatStability",
    "title": "UI.TitleScreen",
    "map": "UI.FieldMap",
    "direct": "Missions.DeliveryRoundTrip",
    "restart": "Missions.DeliveryRoundTrip",
    "physics": "Physics.PlanetEnvironment Physics.LoadResponse Physics.MovingFrames Physics.CargoExposure Logistics.ContractRegistry Logistics.SharedTripCost Logistics.Handover Logistics.EmptyLegAccounting",
    "journey": "Physics.FreightVoyage",
}
FLAGS = {
    "turns": ["-PhysicsTenTurns"],
    "journey": ["-FreightVoyage", "-PhysicsTrace"],
    "direct": ["-PhysicsTrace"],
    "restart": ["-VerifyDeliveryRestart"], "west": ["-WestSave"],
    "title": ["-TitleSettingsTest", "-TitleEvidence"], "map": ["-FieldMapEvidence"],
    "measure": ["-DockMeasure", "-csvCaptureFrames=2000", "-csvCategories=Exclusive,Chaos,ChaosPhysicsTimers,PhysicsVerbose,Memory"], "lift": ["-HabitatCheckpoints"], "stable": ["-HabitatTrack"],
}

def run(game, output, case, fps, profile):
    tests = ["StarProject." + x for x in CASES[case].split()]
    folder = output / case
    folder.mkdir(parents=True,exist_ok=False)
    user = output / ("User-" + ("direct" if case == "restart" else case))
    user.mkdir(exist_ok=True)
    log = folder / "run.log"
    quality = "r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.VSync 0,t.MaxFPS 0,"
    args = [str(game), "-windowed", "-RenderOffscreen", "-d3d12", "-nosplash", "-unattended",
            "-ForceRes", "-ResX=1600", "-ResY=900", "-UserDir="+str(user),
            "-SurveyTestProfile="+profile, "-abslog="+str(log), "-TestExit=Automation Test Queue Empty",
            "-ExecCmds="+quality+"Automation RunTests "+"+".join(tests),
            "-HabitatOutput="+str(folder), "-DockOutput="+str(folder), "-FreightEvidence="+str(folder),
            "-PhysicsOutput="+str(folder), *FLAGS.get(case,[])]
    # Fast test queues can exit before the last automation controller
    # messages have been flushed. Keep verbose flight traces buffered.
    if case in ("physics","core","environment"):
        args.append("-FORCELOGFLUSH")
    if fps:
        args += ["-benchmark","-fps="+str(fps)]
    (folder/"args.json").write_text(json.dumps(args,indent=2),encoding="utf-8")
    print("Starting",case,folder,flush=True)
    proc = subprocess.run(args,creationflags=subprocess.CREATE_NO_WINDOW,timeout=3600)
    data = log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""
    frames = re.findall(r"PHYSICS_FRAME,([^\r\n]+)", data)
    if frames:
        with (folder/"motion.csv").open("w",newline="",encoding="utf-8") as stream:
            writer = csv.writer(stream)
            writer.writerow(("frame time_s dt_s body deck pilot boost precision datum_m in_x in_y in_z oppose_x oppose_y oppose_z "
                             "x_cm y_cm z_cm vx_cm_s vy_cm_s vz_cm_s blocked_x_cm blocked_y_cm blocked_z_cm "
                             "tx_N ty_N tz_N gx_N gy_N gz_N drag_x_N drag_y_N drag_z_N mass_kg condition balance physics_us").split())
            writer.writerows(row.split(",") for row in frames)
    passed = re.findall(r"Test Completed\. Result=\{Success\} Name=\{[^}]+\} Path=\{([^}]+)\}",data)
    errors = [line for line in data.splitlines() if "LogAutomationController: Error:" in line or
              "Fatal error" in line or "No automation tests matched" in line]
    if case == "turns":
        cycles = folder/"ten-turns.csv"
        if not cycles.exists() or len(cycles.read_text(encoding="utf-8-sig").splitlines()) != 11:
            errors.append("Missing ten continuous rendered revolutions")
    ok = proc.returncode == 0 and not errors and sorted(passed)==sorted(tests)
    result = dict(case=case,ok=ok,passed=passed,expected=tests,errors=errors,exit=proc.returncode)
    (folder/"result.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
    print(case,"PASS" if ok else "FAIL",passed,errors[:3],flush=True)
    return ok

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("game",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("cases",nargs="+",choices=CASES)
    parser.add_argument("--fps",type=int,default=30,help="0 for real time")
    options=parser.parse_args()
    ok=True
    for case in options.cases:
        if case!="restart":
            profile="Phys"+uuid.uuid4().hex
        elif "direct" not in options.cases or not (options.output/"direct"/"result.json").exists():
            parser.error("Run direct and restart together.")
        else:
            args=json.loads((options.output/"direct"/"args.json").read_text(encoding="utf-8"))
            profile=next(x.split("=",1)[1] for x in args if x.startswith("-SurveyTestProfile="))
        ok=run(options.game.resolve(strict=True),options.output.resolve(),case,options.fps,profile) and ok
    raise SystemExit(0 if ok else 1)
