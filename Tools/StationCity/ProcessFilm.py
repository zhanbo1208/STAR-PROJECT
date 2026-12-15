"""Encode StationMachineUse -ProcessFilm at presentation time with its own stereo master."""
from pathlib import Path
import csv
import json
import shutil
import subprocess
import sys
import wave
import numpy as np

run=Path(sys.argv[1]).resolve()
dest=Path(sys.argv[2]).resolve()
root=Path(__file__).resolve().parents[2]
ffmpeg=shutil.which("ffmpeg") or next((root/"Build/RouteVideoTools/imageio_ffmpeg/binaries").glob("ffmpeg*.exe"))
with (run/"frames.csv").open(encoding="utf-8-sig") as f:
    rows=list(csv.DictReader(f))
frames=sorted((run/"frames").glob("*.jpg"))
with wave.open(str(run/"Machinery.wav"),"rb") as w:
    rate=w.getframerate()
    duration=w.getnframes()/rate
    assert w.getnchannels()==2 and w.getsampwidth()==2
    stereo=np.frombuffer(w.readframes(w.getnframes()),dtype="<i2").reshape(-1,2).astype(float)/32768
times=[float(r["seconds"]) for r in rows]
assert len(rows)==len(frames)>200 and times[-1]<duration+.18 and duration>30.
assert all(int(f.stem)==i==int(rows[i]["frame"]) for i,f in enumerate(frames))
assert all(a<b for a,b in zip(times,times[1:]))
times[0]=0.
concat=["ffconcat version 1.0"]
for i,p in enumerate(frames):
    end=times[i+1] if i+1<len(frames) else max(duration,times[i]+.001)
    concat.extend([f"file 'frames/{p.name}'","option framerate 1000",f"duration {end-times[i]:.7f}"])
if duration-times[-1]>.002:concat.extend([f"file 'frames/{frames[-1].name}'","option framerate 1000"])
(run/"frames.ffconcat").write_text("\n".join(concat)+"\n",encoding="utf-8")
meta=[";FFMETADATA1","title=Meridian Station / B"]
events=[]
for i,name in enumerate(("密封件加工","矿物检测","循环水回收","行李输送 01","行李输送 02")):
    indices=[j for j,r in enumerate(rows) if int(r["stop"])==i]
    assert len(indices)>20 and all(any(int(rows[j]["phase"])==phase for j in indices) for phase in (1,3,4,5,6,7))
    start,end=times[indices[0]],times[indices[-1]]
    mid=times[next(j for j in indices if int(rows[j]["phase"])==3)]
    slow=times[next(j for j in indices if int(rows[j]["phase"])==5)]
    rms=np.sqrt(np.mean(stereo[int(mid*rate):int(slow*rate)]**2,axis=0))
    assert np.min(rms)>.0001
    # In the steady part of the cycle each drive runs slightly above its
    # nominal frequency. Check the recorded game bus, including attenuation.
    signal=stereo[int((mid+1.)*rate):int((slow-.85)*rate),0]
    nominal=(93,201,58,73,73)[i]
    spectrum=np.abs(np.fft.rfft(signal*np.hanning(len(signal))))
    freq=np.fft.rfftfreq(len(signal),1./rate)
    peak=freq[np.argmax(spectrum)]
    assert min(abs(peak-nominal*k*1.038) for k in (1,2,3))<5.,(name,peak)
    events.append(dict(chapter=name,start=start,end=end,frames=len(indices),run_stereo_rms=rms.tolist(),peak_hz=float(peak)))
    meta.extend(["[CHAPTER]","TIMEBASE=1/1000",f"START={int(1000*start)}",f"END={int(1000*end)}",f"title={name}"])
(run/"process.ffmeta").write_text("\n".join(meta)+"\n",encoding="utf-8")
common=[str(ffmpeg),"-hide_banner","-loglevel","error","-xerror"]
subprocess.run(common+["-y","-safe","0","-f","concat","-i",str(run/"frames.ffconcat"),"-i",str(run/"Machinery.wav"),
    "-f","ffmetadata","-i",str(run/"process.ffmeta"),"-map","0:v:0","-map","1:a:0","-map_metadata","2","-map_chapters","2",
    "-fps_mode","vfr","-enc_time_base","1:1000","-video_track_timescale","48000","-c:v","libx264","-threads","6",
    "-preset","fast","-crf","17","-pix_fmt","yuv420p","-c:a","aac","-b:a","192k","-movflags","+faststart",str(dest)],check=True)
subprocess.run(common+["-threads","3","-i",str(dest),"-map","0:v:0","-map","0:a:0","-fps_mode:v","passthrough",
    "-enc_time_base:v","demux","-f","null","-"],check=True)
(run/"recording.json").write_text(json.dumps(dict(frames=len(frames),duration=duration,rate=rate,events=events,
    full_decode="passed"),ensure_ascii=False,indent=2),encoding="utf-8")

