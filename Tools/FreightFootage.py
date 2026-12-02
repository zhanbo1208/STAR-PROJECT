"""Encode the packaged viewport captures with their measured wall-clock timing."""
from pathlib import Path
import shutil
import subprocess
import sys

evidence=Path(sys.argv[1]).resolve()
film=evidence/"film"
lines=(film/"timing.txt").read_text(encoding="utf-8-sig").splitlines()
timing=[(float(time),frame) for time,frame,stage in (line.split() for line in lines)]
entries=["ffconcat version 1.0"]
for index,(at,name) in enumerate(timing):
    entries.extend([f"file {name}",f"duration {(timing[index+1][0]-at if index+1<len(timing) else .1):.6f}"])
entries.append(f"file {timing[-1][1]}")
sequence=film/"route.ffconcat"
sequence.write_text("\n".join(entries)+"\n",encoding="ascii")
ffmpeg=shutil.which("ffmpeg")
if not ffmpeg:
    vendor=Path(__file__).resolve().parents[1]/"Build/RouteVideoTools/imageio_ffmpeg/binaries"
    ffmpeg=next(vendor.glob("ffmpeg*.exe"))
subprocess.run([str(ffmpeg),"-hide_banner","-loglevel","error","-y","-f","concat","-safe","1","-i",str(sequence),
                "-vf","fps=24,scale=1280:720:flags=lanczos","-c:v","libx264","-preset","fast","-crf","19","-pix_fmt","yuv420p",
                "-movflags","+faststart",str(evidence/"Aster-haul.mp4")],check=True)
print(f"{len(timing)} captured frames, {timing[-1][0]-timing[0][0]:.2f} seconds")
