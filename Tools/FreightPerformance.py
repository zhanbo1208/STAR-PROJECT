"""Summarise wall-frame intervals and DXGI local segment usage in the packaged approach."""
from datetime import datetime,timedelta,timezone
from pathlib import Path
from statistics import median,quantiles
import csv
import json
import re
import sys

folder=Path(sys.argv[1])
with (folder/"approach-frames.txt").open(encoding="utf-8-sig") as f:
    rows=[{k:float(v) for k,v in r.items()} for r in csv.DictReader(f,delimiter=" ")]
approach=[r for r in rows if r["stable"]==0]
end=rows[-1]["seconds"]
stable=[r for r in rows if r["stable"] and r["seconds"]>=end-5]
def summarize(section):
    frames=[r["wall_ms"] for r in section]
    return dict(frames=len(frames),median_ms=round(median(frames),3),
                p95_ms=round(quantiles(frames,n=100,method="inclusive")[94],3),max_ms=max(frames),
                peak_process_local_MiB=max(r["process_local_mib"] for r in section))
worst=max(approach,key=lambda r:r["wall_ms"])
data=dict(resolution=[1280,720],rhi="D3D12 SM5",duration_seconds=end,
          start_range_m=approach[0]["distance_m"],end_range_m=stable[-1]["distance_m"],
          approach=summarize(approach),stable_last_5s=summarize(stable),
          longest_frame_at_m=worst["distance_m"],longest_frame_at_tier=int(worst["tier"]),
          per_tier={int(t):summarize([r for r in approach if r["tier"]==t]) for t in sorted({r["tier"] for r in approach})},
          peak_process_local_MiB=max(r["process_local_mib"] for r in rows))
if (folder/"adapter-memory.csv").exists():
    # UE logs in UTC. nvidia-smi on Windows timestamps adapter-wide samples in local time.
    match=re.search(r'\[([\d.:-]+)\]\[\s*\d+\]LogAutomationWorker: Received RunTests FirstApproach',
                    (folder/"Performance.log").read_text(encoding="utf-8-sig",errors="replace"))
    epoch=datetime.strptime(match[1],"%Y.%m.%d-%H.%M.%S:%f").replace(tzinfo=timezone.utc).astimezone().replace(tzinfo=None)
    values=[]
    with (folder/"adapter-memory.csv").open(encoding="utf-8-sig") as f:
        for r in csv.reader(f):
            if len(r)!=4 or "5060" not in r[1]:continue
            stamp=datetime.strptime(r[0],"%Y/%m/%d %H:%M:%S.%f")
            if epoch<=stamp<=epoch+timedelta(seconds=end):
                values.append(int(r[2].split()[0]))
    if values:
        data["adapter_samples"]=len(values)
        data["peak_adapter_used_MiB"]=max(values)
(folder/"performance.json").write_text(json.dumps(data,indent=2)+"\n",encoding="utf-8")
print(json.dumps(data,indent=2))
