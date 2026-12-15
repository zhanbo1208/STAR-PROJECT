"""Build a periodic four-channel scalar field for GinkgoShader.py. NumPy + SciPy.
R = quarter sawn oak, G = mineral aggregate, B = fissured bark, A = woven linen.
The material differentiates these in surface space to share colour and relief.
"""
from pathlib import Path
import struct
import numpy as np
from scipy.ndimage import map_coordinates

n=1024
rng=np.random.default_rng(747)
y,x=np.mgrid[0:n,0:n].astype("f")/n
tau=2*np.pi


def field(w,h=None,u=x,v=y):
    h=h or w
    grid=rng.normal(size=(h,w)).astype("f")
    return map_coordinates(grid,[v*h,u*w],order=3,mode="grid-wrap")


def pack(a):
    return np.clip((a-a.mean())*(42./a.std())+128,2,253).astype('uint8')


def lump(u,v,a,b):
    return np.exp(-(((x-u+.5)%1-.5)/a)**2-(((y-v+.5)%1-.5)/b)**2)


def oak():
    # Growth rings are deflected around knots, then split into pores and rays.
    v=y+.013*field(3,6)+.003*field(5,29)
    stain=0
    for a,b in [(.248,.247),(.641,.748),(.029,.935)]:
        v+=.063*np.sin(tau*(y-b))*lump(a,b,.146,.055)
        stain+=1.51*lump(a,b,.04,.009)+.284*lump(a,b,.142,.02)
    phase=tau*(v*32+.29*field(4,18,x,v)+.055*field(25,38,x,v))
    rings=(.5+.5*np.cos(phase))**5
    fiber=field(24,459,x,v)
    pores=np.maximum(field(62,488,x,v)-.826,0)
    return pack(.38*field(7,133,x,v)+.44*field(4,33,x,v)+.21*fiber-.41*pores-.61*rings-stain+.099*field(288))


def stone():
    strata=field(4)+.63*field(13)+.34*field(29)+.24*field(57)
    grit=field(227)+.61*field(427)+.48*rng.normal(size=x.shape)
    fissure=np.exp(-9*np.abs(strata+.08*field(184)))
    pits=np.minimum(0,field(144)+1.48)
    return pack(.27*strata+.335*grit+.71*pits-.66*fissure+.184*field(91))


def bark():
    u=x+.017*field(13,5)+.006*field(45,9)+.0021*field(128,31)
    ridge=field(48,9,u,y)
    deep=-np.exp(-((ridge-.145)/.264)**2)
    crack=-np.exp(-((field(164,25,u,y)+.112)/.177)**2)
    base=field(41,8,u,y)+.51*field(126,29,u,y)+.243*field(215,67,u,y)
    return pack(1.18*deep+.498*crack+.473*base+.195*field(444,354)+.17*field(163,57,u,y))


def weave():
    a=(x+.0006*field(31,12))*112
    b=(y+.0006*field(12,31))*142
    t=np.sin(a*np.pi)*np.sin(b*np.pi)
    warp=np.abs(np.sin(a*np.pi))**.52
    weft=np.abs(np.sin(b*np.pi))**.41
    thread=.12*field(65,7)+.12*field(8,52)+.101*field(225)+.115*field(392)
    return pack(.29*t+warp+weft+thread)


if __name__=="__main__":
    dest=Path(__file__).resolve().parents[2]/"ArtSource/OrbitalStation/City/Ginkgo/T_GinkgoRelief.tga"
    # Top-left origin, BGRA, linear channels with independent height fields.
    with dest.open("wb") as f:
        f.write(struct.pack("<BBBHHBHHHHBB",0,0,2,0,0,0,0,0,n,n,32,40))
        f.write(np.stack([bark(),stone(),oak(),weave()],axis=2).tobytes())
    print(dest,dest.stat().st_size)
