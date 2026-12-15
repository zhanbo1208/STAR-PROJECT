"""Metre-registered survey mask for the graded valley around Meridian.

Run the Development game's Fieldwork review with -FieldSurveyGrade to sample
the original ground. 32 m posts cover [-4096,28672] x [-8192,8192] metres
east and north of the main stand. World-space map axes are east and north.
"""
import argparse
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates
from PIL import Image

here=Path(__file__).resolve().parent
output=here.parent/'GeologyScans'/'T_MeridianFan.png'
measured=here/'ValleyGrade.npz'
def record(raw):
    heights=np.fromfile(raw,dtype='<f4').reshape((513,1025))
    assert np.all(np.isfinite(heights)) and np.ptp(heights)>25.
    np.savez_compressed(measured,radial_mm=np.rint(1000*heights).astype('<i4'),
                        origin_m=[-4096,-8192],spacing_m=32)
    assert np.max(np.abs(np.load(measured)['radial_mm']*.001-heights))<.0006

def smooth(a,b,x):
    g=np.clip((x-a)/(b-a),0.,1.)
    return g*g*(3.-2.*g)

def tributaries(z):
    # Eight-way descent with a small distribution fan over the two steepest
    # neighbours. Keep the terminal playa dark at the lobe's toe.
    y,x=np.indices(z.shape,dtype='i')
    slopes=[]
    dest=[]
    for a,b in ((1,0),(0,-1),(-1,0),(0,1),(-1,1),(1,1),(1,-1),(-1,-1)):
        target=np.clip(y+a,0,z.shape[0]-1)*z.shape[1]+np.clip(x+b,0,z.shape[1]-1)
        dest.append(target.ravel())
        slopes.append(((z-z.ravel()[target])*(.70710678 if a and b else 1.)).ravel())
    steep=np.array(slopes,dtype='f')
    cells=np.array(dest)
    seq=np.arange(z.size)
    i=steep.argmax(axis=0)
    low=cells[i,seq]
    weight=steep[i,seq]
    steep[i,seq]=0.
    i=steep.argmax(axis=0)
    alt=cells[i,seq]
    share=np.clip(steep[i,seq]/np.maximum(.0001,weight)-.55,0.,.43)
    flow=np.zeros(z.size,'f')
    carrying=(weight>.0).astype('f')
    for _ in range(64):
        flow+=carrying
        carrying=.988*((np.bincount(low,carrying*(1.-share),minlength=z.size)
                       +np.bincount(alt,carrying*share,minlength=z.size))*(weight>0.))
    return np.log(1.+flow.reshape(z.shape))

def weather():
    survey=np.load(measured)
    h=survey['radial_mm'].astype('f')*.001
    scale=16
    y,x=np.indices((1024,2048),dtype='f')
    y=(y+.5)*scale-8192.
    x=(x+.5)*scale-4096.
    rng=np.random.default_rng(4149)
    def noise(w,d=None,u=x,v=y):
        if d is None:d=w
        n=rng.standard_normal((max(16,int(16384/d)),max(16,int(32768/w)))).astype('f')
        return map_coordinates(n,[v/d,u/w],order=3,mode='grid-wrap')
    coarse=noise(1050)
    folds=noise(480,246,x+.35*y,y-.31*x)
    warp=noise(224)
    fine=noise(84)
    grit=noise(31.)
    # Match the catchments at broad scale. Short wavelengths meander within
    # them instead of repeating the triangles of the sampled elevation mesh.
    px=x+77.*noise(311)+18.*noise(78)+6.*grit
    py=y+65.*noise(287)+17.*warp+7.*noise(62)
    base=map_coordinates(h,[(py+8192.)/32.,(px+4096.)/32.],order=3,mode='nearest')
    floor=base+.82*coarse+.43*folds+.12*warp+.03*fine
    channels=tributaries(floor[::2,::2])
    flow=map_coordinates(channels,[(y+8192.+27.*fine+8.*grit)/32.,
                                   (x+4096.+16.*grit+21.*warp)/32.],mode='nearest')
    run=smooth(1.88,5.35,flow)
    levee=gaussian_filter(run,1.6)
    toe=gaussian_filter(levee,7.)
    gy,gx=np.gradient(gaussian_filter(base,2.),scale)
    relief=np.hypot(gx,gy)
    shelter=base-gaussian_filter(base,10.)
    dust=smooth(-.98,1.6,-shelter*.28+coarse*.4-folds*.33+warp*.22+toe*2.7-run*.50)
    # Narrower, discontinuous basalt ribs on the interfluves. Low washes
    # round the exposed noses. Conchoidal edges remain below the hectare scale.
    step=(base*.124+coarse*.263+folds*.38+warp*.154+fine*.073+grit*.024)%1.
    escarp=smooth(.49,.79,step)*(1.-smooth(.85,1.,step))
    strat=smooth(.01,.126,relief+.025*warp+.045*folds+.009*grit+.018*coarse)
    exposed=np.clip((.69+escarp*.36)*strat-dust*.39-run*.26+.103*fine+.04*grit,0.,1.)
    flake=noise(176.,21.,x+y*.26,y-x*.23+33.*warp+80.*coarse+8.*fine)
    deposit=.51+.062*coarse-.071*warp+.045*folds+.044*fine+.029*grit+.026*flake
    deposit+=.121*dust-.19*run+.08*levee-.126*escarp*exposed-.107*strat
    # Disturbed shoulders along the same line as the operational express.
    rail=-660.*np.sin(np.pi*np.clip((x-220.)/9400.,0.,1.))**2
    apron=np.maximum(abs(x+253.)-353.,abs(y)-371.)
    line=np.maximum(np.abs(y-rail)-22.,np.abs(x-5040.)-4900.)
    city=np.hypot((x-15000.)/4800.,y/4330.)
    grade=(1.-smooth(.66,1.18,city+.031*folds+.035*warp+.024*fine))
    disturbance=np.maximum(grade*.76,1.-smooth(0.,124.,np.minimum(apron,line)+22.*warp+12.*fine))
    # Smooth the graded right-of-way, retain wind streaks at its sides.
    deposit=deposit*(1.-.35*disturbance)+disturbance*(.17+.033*flake)
    exposed*=1.-.82*disturbance
    dust=np.clip(dust*(1.-.68*disturbance)+.22*disturbance,0.,1.)
    packed=np.stack([np.clip(deposit,0.,1.),exposed,dust],axis=-1)
    assert np.isfinite(packed).all()
    Image.fromarray(np.rint(packed*255).astype('uint8')).save(output,compress_level=6)
    print(output.name,packed.shape,output.stat().st_size,
          'means',np.round(packed.mean(axis=(0,1)),3),'sd',np.round(packed.std(axis=(0,1)),3))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--survey',type=Path)
    args=parser.parse_args()
    if args.survey:record(args.survey)
    weather()
