"""Deterministic mono machinery loops and the short two-note release chime."""
from pathlib import Path
import wave
import numpy as np

dest=Path(__file__).resolve().parents[2]/"ArtSource/OrbitalStation/City/Blocks"
dest.mkdir(parents=True,exist_ok=True)
hz=32000
t=np.arange(hz*4)/hz
r=np.random.default_rng(45793)
f=np.fft.rfftfreq(len(t),1/hz)


def bed(centre,width):
    z=np.fft.rfft(r.normal(size=t.size))
    d=np.fft.irfft(z*np.exp(-((f-centre)/width)**2))
    return d/(np.std(d)+1e-7)


def tone(freq,phase=0):
    return np.sin(np.pi*2*freq*t+phase)


def strike(freq,decay):
    u=(t*freq)%1
    return (1-np.exp(-u*180))*np.exp(-u*decay)


def write(name,y):
    with wave.open(str(dest/("S_Drive"+name+".wav")),"wb") as w:
        w.setparams((1,2,hz,0,"NONE",""))
        w.writeframes((np.clip(y,-.93,.93)*32767).astype("<i2").tobytes())


power=.82+.16*tone(1.5)
write("Forge",power*(.119*tone(93)+.081*tone(279)+.062*tone(557,2*tone(1.5))
      +.057*bed(1600,660)) + strike(3,7)*(.13*bed(351,100)+.067*bed(2740,350)))
write("Scope",.028*bed(680,370)+.067*tone(402,1.22*tone(2))+.056*tone(201)
      +strike(1.5,4)*(.094*tone(1210)+.066*tone(1815)+.048*bed(780,130)))
write("Roller",.091*tone(73)+.042*tone(146)+.031*bed(482,232)+.044*bed(116,40)
      +strike(4,8)*(.142*bed(303,130)+.088*bed(2120,910))+.052*tone(394,.46*tone(4)))
write("Pump",.091*tone(58)+.05*tone(116)+.065*bed(228,144)+.044*bed(1820,730)*(.84+.14*tone(3))
      +strike(6,5)*.033*bed(837,131))
chime=np.zeros_like(t)
for start,pitch in ((0.,659.25),(.17,987.75)):
    u=np.maximum(t-start,0)
    chime+=(1-np.exp(-230*u))*np.exp(-6*u)*(.27*tone(pitch)+.056*tone(2*pitch))
write("Release",chime[:int(hz*1.33)])

