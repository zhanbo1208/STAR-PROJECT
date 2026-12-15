"""Bake the assembled launch into its existing side and chord parametrisations.
Run SampleLaunchSeams.py first, then python BakeLaunchPaint.py <scratch>/ClearanceBake.npz.
Coordinates and heights below are in metres. Pigment does not contribute to relief.
"""
from pathlib import Path
import argparse,json,hashlib
import numpy as np
from scipy.ndimage import distance_transform_edt,gaussian_filter,map_coordinates
from scipy.interpolate import CubicHermiteSpline
from PIL import Image

BASE=Path(__file__).resolve().parent
SPEC=json.loads((BASE.parent/'SurveyCraft/Geometry.json').read_text())
OUT=BASE/'Maps'
OUT.mkdir(exist_ok=True)
def sat(v):return np.clip(v,0.,1.)
def smooth(v):
    x=sat(v)
    return x*x*(3.-2.*x)
def ridge(distance,width):
    return np.exp(-((distance/width)**2))
def save(key,arr):
    assert np.all(np.isfinite(arr))
    file=OUT/('T_FS_'+key+'.png')
    Image.fromarray(np.rint(sat(arr)*255.).astype(np.uint8)).save(file,compress_level=5)
    return hashlib.sha256(file.read_bytes()).hexdigest()

def loft(stations,values):
    x=np.array(stations); y=np.array(values)
    h=np.diff(x); s=np.diff(y)/h
    m=[s[0]]
    for a,b,u,v in zip(s,s[1:],h,h[1:]):
        m.append(3.*(u+v)/((u+2*v)/a+(2*u+v)/b) if a*b>0 else 0.)
    return CubicHermiteSpline(x,y,m+[s[-1]])

def contact(a,shape):
    # Fill the UV gutters before scaling. Invisible cells must not darken
    # high mips of the glass edge or streak into the tapered tip.
    h,w=shape
    missing=a<0
    ids=distance_transform_edt(missing,return_distances=False,return_indices=True)
    dist=1.-a[tuple(ids)]
    dist=gaussian_filter(dist,.72)
    y=(np.arange(h,dtype='f')+.5)*(len(a)/h)-.5
    x=(np.arange(w,dtype='f')+.5)*(a.shape[1]/w)-.5
    return sat(map_coordinates(dist,np.broadcast_arrays(y[:,None],x),order=1,mode='nearest'))

def basis(slope,shape,wing,lead=None,chord=None,z=None,dx=None):
    # Parameter U follows a station on the tapered wing or a longitudinal
    # hull strip. V points down the image, along the local chord or sidewall.
    # Divide a 2D height derivative by the measured surface distance and
    # remove shear before writing it into the orthogonal tangent frame.
    h,w=shape
    i=distance_transform_edt(~np.isfinite(slope[0]),return_distances=False,return_indices=True)
    y=(np.arange(h,dtype='f')+.5)*(slope.shape[1]/h)-.5
    x=(np.arange(w,dtype='f')+.5)*(slope.shape[2]/w)-.5
    grid=np.broadcast_arrays(y[:,None],x)
    def scale(a):
        return map_coordinates(gaussian_filter(a[tuple(i)],.85),grid,order=1,mode='nearest')
    px,pz=map(scale,slope)
    incidence=1./np.sqrt(1.+px*px+pz*pz)
    if wing:
        drift=(np.gradient(lead)-z*np.gradient(chord))/dx
        vertical=pz+drift*px
        E=1.+drift**2+vertical**2
        F=drift+vertical*px
        G=1.+px**2
    else:
        E=1.+px**2
        F=-px*pz
        G=1.+pz**2
    return E,F,G,smooth((incidence-.215)/.415)

def layers(name,seating,slope):
    wing=(name=='Wing')
    rng=np.random.default_rng(1475 if wing else 5864)
    w,h=4096,(1024 if wing else 2048)
    tex=(h,w)
    x0,z0,L,D=(1.38,0.,10.54,1.) if wing else (-7.41,-1.18,15.6393,4.78)
    x=x0+(np.arange(w,dtype='f')+.5)*L/w
    z=(z0+D-(np.arange(h,dtype='f')+.5)*D/h)[:,None]
    dx=L/w
    def rand(size):return rng.standard_normal(size,dtype='f')
    def field(r,c):
        u=np.arange(w,dtype='f')*c/w
        v=(np.arange(h,dtype='f')*r/h)[:,None]
        return map_coordinates(rand((r,c)),np.broadcast_arrays(v,u),order=3,mode='reflect')
    def period(pos,p):
        return np.abs((pos+p*.5)%p-.5*p)
    if wing:
        y,lead,trail,*_=np.array(SPEC['wing']).T
        chord=(loft(y,lead)(x)-loft(y,trail)(x)).astype('f').clip(.12,4.)
        span_joints=[2.18,2.85,3.7,4.81,5.98,7.25,8.52,9.69,10.64,11.34,11.75]
        longerons=[.15,.67,.79]
        seams=[.011,.014,.008,.034,.009,.027,.011,.021,.008,.008,.006]
        rails=[.024,.031,.019]
        # Retain the precise position of the two red bands in the previous UV.
        paint=1.38+(x-1.38)*10.78/10.54+.405*z
        stripe=sat((.305-np.abs(paint-10.78))/dx+.5)+sat((.047-np.abs(paint-11.245))/dx+.5)
        # Tapered leading cap, no false transverse buttons on the cropped end.
        belt=sat((.037-z)*chord/.004)
        access=[(3.18,.379,.468,.685),(5.791,.443,.476,.48),(9.307,.394,.411,.466)]
        frame_weight=1.-smooth((x-10.52)/1.31)
    else:
        chord=D
        span_joints=[-6.49,-5.94,-4.93,-3.62,-2.28,-1.04,.176,1.56,2.54,3.79,5.28,6.6,7.52]
        longerons=[-.57,.017,1.243,1.89,2.69]
        seams=[.015,.009,.014,.009,.022,.007,.014,.016,.008,.009,.014,.009,.006]
        rails=[.017,.007,.011,.012,.006]
        aft=sat((-.46-x-.59*(1.315-z))/dx)*sat((.254-np.abs(z-1.02))/(D/h))
        mid=sat((x+.91+.59*(.804-z))/dx)*sat((.242-np.abs(z-.718))/(D/h))*sat((.212-x)/dx)
        nose=sat((x-1.53)/dx)*sat((4.58-x-1.36*(z-.64))/dx)*sat((.127-np.abs(z-.694))/(D/h))
        stripe=sat(aft+mid+nose)*sat((x+6.54)/dx)
        belt=sat((-.558-z)/.006)
        access=[(-5.44,.68,.61,.72),(-4.33,.41,.52,.42),(-1.67,-.255,.68,.38),
                (-.43,.51,.55,.75),(2.01,-.248,.55,.36),(3.18,.422,.69,.46),(4.49,.821,.69,.48)]
        frame_weight=1.-.49*smooth((z-1.77)/.23)
    dy=chord/h
    panel=np.full(tex,1.,'f')
    bolt=panel.copy()
    slot=np.zeros(tex,'f')
    # Only major load transfer rims have a wide rolled shadow at flight distance.
    E,F,G,resolve=basis(slope,tex,wing,loft(y,lead)(x).astype('f') if wing else None,chord,z,dx)
    # The sidewall Z samples are already measured in metres. Only the
    # normalized chord coordinate of the wing requires a length multiplier.
    arc=chord if wing else 1.
    det=np.maximum(E*G-F**2,1.)
    pu=np.sqrt(det/G)
    pv=np.sqrt(det/E)
    def radius(du,dv,slice_=None):
        xx,xy,yy=(E,F,G) if slice_ is None else (E[slice_],F[slice_],G[slice_])
        return np.sqrt(np.maximum(0.,xx*du**2+2.*xy*du*dv+yy*dv**2))
    for j,(anchor,size) in enumerate(zip(span_joints,seams)):
        offset=x-anchor
        hit=np.abs(offset)<size*3+.086
        a=np.abs(offset[hit])*pu[:,hit]
        panel[:,hit]=np.minimum(panel[:,hit],a)
        slot[:,hit]=np.maximum(slot[:,hit],ridge(a,size*.61))
        step=.15 if size>.016 else .19
        path=((z-.15)*float(np.interp(anchor,x,chord)) if wing else z)
        along=period(path+.039*j,step)
        s=offset[hit]-np.copysign(.026+.44*size,offset[hit])
        c=radius(s,-along,np.s_[:,hit])
        bolt[:,hit]=np.minimum(bolt[:,hit],c)
    for j,(center,size) in enumerate(zip(longerons,rails)):
        delta=(z-center)*arc
        b=np.abs(delta)*pv
        np.minimum(panel,b,out=panel)
        gap=b/np.maximum(chord/2.04,.39) if wing else b
        np.maximum(slot,ridge(gap,size*.61),out=slot)
        near=period(x+.049*j,.159 if j%2 else .226)
        b=delta-np.copysign(.024+.48*size,delta)
        np.minimum(bolt,radius(near,-b),out=bolt)
    chip=np.zeros(tex,'f')
    tab=np.zeros(tex,'f')
    for cx,cz,width,height in access:
        sub=np.ix_(np.ones(h,bool),np.abs(x-cx)<width*.5+.13)
        a=np.abs(x[None,sub[1][0]]-cx)-width*.5
        b=np.abs(z-cz)*(float(np.interp(cx,x,chord)) if wing else 1.)-height*.5
        r=.056
        d=np.hypot(np.maximum(a+r,0),np.maximum(b+r,0))+np.minimum(np.maximum(a,b)+r,0)-r
        panel[sub]=np.minimum(panel[sub],np.abs(d))
        slot[sub]=np.maximum(slot[sub],ridge(d,.008))
        du=(x[None,sub[1][0]]-cx)
        du=du-np.copysign(width*.5-.042,du)
        dv=(z-cz)*(float(np.interp(cx,x,chord)) if wing else 1.)
        dv=dv-np.copysign(height*.5-.041,dv)
        bolt[sub]=np.minimum(bolt[sub],radius(du,-dv,sub)*.765)
        tab[sub]=np.maximum(tab[sub],sat(.5-d/.005))
        chip[sub]=np.maximum(chip[sub],ridge(d,.037)*(.68+.32*np.cos(a*37.+b*18.)))
    rows=np.searchsorted(longerons,z); cols=np.searchsorted(span_joints,x)
    coat=rand((len(longerons)+1,len(span_joints)+1))[rows,cols].clip(-1.49,1.49)
    frame_weight=frame_weight*resolve
    slot*=frame_weight
    bolt_head=sat((.0078-bolt)/.0026)*frame_weight
    washer=ridge(bolt-.0069,.00194)*frame_weight
    drive=sat((.00271-bolt)/.00157)*frame_weight
    del bolt


    occlusion=contact(seating,tex)
    fine=rand(tex)
    brush=field(189,443)
    cloud=field(34,91)
    grit=sat(.436+.198*brush+.217*cloud+.077*fine)
    dust=grit*sat(.76*ridge(panel,.036)+.57*chip+.56*occlusion+.24*belt)
    # A service chip is restricted to a worked lip. Intact pigment, including
    # the red band, has zero metallic response.
    abraded=sat((.49*brush+.179*fine+.29*cloud-.78)*2.87)*chip*ridge(panel,.011)
    metal=sat(.97*bolt_head+.91*abraded)
    broad=np.ones(tex,'f')
    satin=np.zeros(tex,'f')
    if wing:
        # One long rolled cap, two replaceable outer panels and the trailing
        # flexible strip form the pattern, with wider quiet areas in between.
        def bay(a,b):return smooth((x-a+.010)/.020)*smooth((b-x+.010)/.020)
        cap=smooth((.151-z)/.012)
        aft=smooth((z-.665)/.013)*(1.-smooth((z-.793)/.008))
        flap=smooth((z-.786)/.016)
        box=sat(1.-cap-aft-flap)
        broad-=.083*cap+.208*aft+.097*flap
        broad-=box*(.078*bay(1.38,2.85)+.041*bay(4.81,7.25)+.123*bay(7.25,8.52))
        broad+=box*.024*bay(3.7,4.81)
        broad-=.102*bay(2.85,4.81)*flap
        # Finish changes over a real-length lap stay in the first few mips.
        for joint in (2.85,4.81,7.25,9.69):
            broad-=ridge(np.abs(x-joint)-.023,.039)*(.081+.079*aft)
        broad-=.078*ridge(z-.665,.041)
        broad=1.+(broad-1.)*(1.-stripe*.84)
        satin+=-.099*cap+.083*aft+.026*flap
        satin+=box*(.072*bay(2.85,4.81)-.049*bay(7.25,8.52))
        satin+=.053*ridge(z-.669,.046)
        # A shallow pressed crown between stringers. No seam crosses a red
        # paint boundary unless the same seam also crosses bare ivory.
        roll=.0014*np.sin((z-.15)*np.pi/.52)*np.sin((x-4.81)*np.pi/2.44)*box
        roll+=.00094*ridge(z-.183,.042)-.00152*ridge(z-.694,.048)
    else:
        broad-=.108*belt+.032*(z>1.89)
        broad-=.051*((x>1.56)&(x<2.54)&(z<.017))
        broad-=.119*((x< -4.93)&(z>1.243))
        broad+=.025*((x>-1.04)&(x<.176)&(z>.017)&(z<1.243))
        satin+=.096*belt-.049*((x>1.56)&(x<2.54)&(z<.017))
        roll=.00082*np.sin((x+.879)*4.7)*np.sin((z+.816)*3.19)
    broad*=1.+.016*coat+.0058*brush+.0062*fine+.011*cloud-.081*tab-.083*belt
    colour=np.empty((h,w,3),dtype='f')
    for i,(ivory,red,alloy) in enumerate(zip((.846,.826,.766),(.682,.189,.103),(.681,.669,.638))):
        v=(ivory+(red-ivory)*stripe)*broad
        v=v*(1.-metal)+metal*alloy
        colour[:,:,i]=v*(1.-.476*slot-.244*washer-.421*drive-dust*(.139+.059*i))
    # Registered relief is sampled at the true local chord length. A linear
    # DirectX normal has positive green pointing toward the next image row.
    recess=gaussian_filter(-.00265*slot+.00048*ridge(panel-.012,.005)
        -.0011*washer-.00109*drive+.000201*bolt_head-.00128*tab
        +.000054*brush+.000018*fine+roll,(.51,.57))
    del drive,washer,bolt_head,roll
    ny,nx=np.gradient(-recess)
    nx/=dx;ny/=dy
    root=np.sqrt(E)
    nx/=root
    ny=(ny-nx*F/root)/pv
    if wing:
        nx*=smooth(chord/.34)
        ny*=smooth(chord/.34)
    del E,F,G,root,pu,pv,det
    normal=np.stack((nx,ny,np.ones(tex,'f')),axis=2)
    normal/=np.linalg.norm(normal,axis=2,keepdims=True)
    ao=1.-.326*slot-.12*chip-.476*occlusion-.074*dust
    rough=.408+satin-.062*stripe+.019*coat+.023*cloud+.028*brush+.017*fine
    rough+=.133*slot+.134*dust-.088*metal+.044*tab
    rough=np.clip(rough,.211,.788)
    info=dict(size=[w,h],roughness=np.percentile(rough,[2,50,98]).tolist(),
              mean_metal=float(metal.mean()),bare_percent=float((metal>.5).mean()*100),
              ao_percentiles=np.percentile(ao,[1,10,50,95]).tolist(),
              normal_peak=float(np.max(abs(normal[:,:,:2]))),
              max_paint_metal=float(np.max(metal[(abraded==0)&(metal<1.e-5)])))
    print(name,info,flush=True)
    info['hashes']={name+'Color':save(name+'Color',colour),name+'Normal':save(name+'Normal',.5+.5*normal),
                    name+'ORM':save(name+'ORM',np.stack((ao,rough,metal),axis=-1))}
    return info

def main():
    p=argparse.ArgumentParser()
    p.add_argument('input',type=Path)
    args=p.parse_args()
    with np.load(args.input) as samples:
        results={name:layers(name,samples[name],samples[name+'Slope']) for name in ('Wing','Hull')}
    (OUT/'LaunchMaps.json').write_text(json.dumps(results,indent=2)+'\n')
if __name__=='__main__':
    main()
