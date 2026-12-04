"""Independently check the packaged flight ledger against the exported freight directory."""
import csv
import itertools
import json
from pathlib import Path
import re
import sys

folder=Path(sys.argv[1])
sites=json.loads((folder/"stations.json").read_text(encoding="utf-8-sig"))
catalog={"Freight/"+site["id"] for site in sites}
log=(folder/"QuantumRoutes.log").read_text(encoding="utf-8-sig",errors="replace")
live=int(re.search(r"(\d+) live beacons, \d+ successful native flights",log)[1])
with (folder/"quantum-routes.csv").open(encoding="utf-8-sig",newline="") as stream:
    flights=list(csv.DictReader(stream))
routes={(r["from"],r["to"]) for r in flights}
origins={a for a,b in routes}
expected={(a,b) for a,b in itertools.permutations(origins,2)}
assert len(origins)==live and origins=={b for a,b in routes} and catalog<=origins
assert len(routes)==len(flights) and routes==expected
assert all(r["result"]=="OK" and 10<=float(r["flight_seconds"])<=15 and
           abs(float(r["release_km"])-15)<=.01 and float(r["min_sampled_agl_km"])>.0016 for r in flights)
dispatch=set()
for s in sites:
    if s["id"]==s["hub"]:continue
    hub,mine="Freight/"+s["hub"],"Freight/"+s["id"]
    dispatch.update(((hub,mine),(mine,hub)))
assert dispatch<=routes
data=dict(beacons=live,directed_flights=len(flights),failed=0,missing=0,duplicates=0,
          freight_to_freight=sum(a in catalog and b in catalog for a,b in routes),
          assigned_hub_mine_both_directions=len(dispatch),non_freight_beacons=sorted(origins-catalog),
          duration_s=[min(float(r["flight_seconds"]) for r in flights),max(float(r["flight_seconds"]) for r in flights)],
          min_observed_agl_km=min(float(r["min_sampled_agl_km"]) for r in flights),
          max_release_error_m=max(abs(float(r["release_km"])-15)*1000 for r in flights),
          wheel_selection_routes=sum(int(r["cycle_steps"])>0 for r in flights))
(folder/"route-summary.json").write_text(json.dumps(data,indent=2),encoding="utf-8")
print(json.dumps(data))
