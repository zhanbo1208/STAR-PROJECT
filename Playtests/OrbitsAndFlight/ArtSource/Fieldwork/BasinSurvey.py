"""Place exposed lips and gravel from the measured drainage, preserving routes.
Blender pieces run along X. The cut face of the lens is on Unreal +Y.
"""
from pathlib import Path
import csv
import numpy as np
from scipy.ndimage import map_coordinates,gaussian_filter
from scipy.spatial import cKDTree
from PIL import Image

here=Path(__file__).resolve().parent
folder=here.parents[1]/'Content'/'SurveyData'
raw=np.load(here/'ValleyGrade.npz')['radial_mm'].astype('f')*.001
image=np.asarray(Image.open(here.parent/'GeologyScans'/'T_MeridianFan.png'))
photo=image[:,:,1].astype('f')/255.
resolution=32.
def sample(a,x,y,delta):
    return map_coordinates(a,[(y+8192.)/delta,(x+4096.)/delta],order=1,mode='nearest')
def at(x,y):return sample(raw,x,y,resolution)
def rail(x):return -660.*np.sin(np.pi*np.clip((x-220.)/9400.,0.,1.))**2

def generate():
    rng=np.random.default_rng(442750)
    with (folder/'MeridianConnections.csv').open() as stream:
        roads=np.loadtxt(stream,delimiter=',',skiprows=1)
    spine=roads[roads[:,0]<=5]
    network=cKDTree(spine[:,1:3])
    lines=[]
    def scatter(label,x,y,angle,size,width,height):
        for i in range(len(x)):
            lines.append((label,x[i],y[i],angle[i],size[i],width[i],height[i]))
    # Exposed stone on shallow scarps. The shoulder follows a contour, turning
    # parallel to the longitudinal strike where relief diminishes.
    sy,sx=np.gradient(gaussian_filter(raw,.8),resolution)
    trialX=rng.uniform(-3000.,25400.,46000)
    trialY=rng.uniform(-5500.,5500.,len(trialX))
    dx=sample(sx,trialX,trialY,32.)
    dy=sample(sy,trialX,trialY,32.)
    slope=np.hypot(dx,dy)
    exposure=sample(photo,trialX,trialY,16.)
    close=(abs(trialY-rail(trialX))<1060.)&(trialX>680.)&(trialX<9740.)
    zone=(trialX<9870.)|(abs(trialY)>4900.)|(trialX>20250.)
    weight=(.11+np.minimum(.58,3.*slope)+.86*exposure)*np.where(close,6.5,1.)
    valid=zone&((trialX<-1270.)|(trialX>560.)|(abs(trialY)>1300.))
    valid&=(trialX<20700.)|(trialX>21720.)|(abs(trialY-1350.)>440.)
    good=np.where(valid&(slope<.179)&(slope>.009))[0]
    sel=rng.choice(good,319,replace=False,p=weight[good]/weight[good].sum())
    selected=[]
    for i in sel:
        along=np.arctan2(dx[i],-dy[i])+rng.normal(0.,.148)
        if slope[i]<.035:along=.35+.25*np.sin(.0012*trialX[i])+rng.normal(0.,.153)
        n=rng.integers(5,14)
        main=1. if close[i] else rng.uniform(1.26,2.06)
        d=(np.arange(n)-n*.5)*rng.uniform(12.,23.)*main
        cross=8.*np.sin(d*.054)+rng.normal(0.,4.,n)
        x=trialX[i]+d*np.cos(along)-cross*np.sin(along)
        y=trialY[i]+d*np.sin(along)+cross*np.cos(along)
        length=main*rng.uniform(.61,1.19,n)
        yaw=np.degrees(along)+rng.normal(0.,8.7,n)
        reach=15.36*length
        dist,near=network.query(np.stack((x,y),axis=1))
        clear=dist>reach+np.maximum(6.,spine[near,3])+5.
        clear&=abs(y-rail(x))>27.+reach
        clear&=(x<9850.)|(x>20232.)|(abs(y)>4890.)
        clear&=(x<20630.)|(x>21720.)|(abs(y-1350.)>420.)
        clear&=(x<-1110.)|(x>526.)|(abs(y)>1250.)
        # Check the elevation residual along the chord. A convex top needs
        # extra embed; a trough leaves the ends in the air.
        xx=.72*reach*np.cos(np.radians(yaw));yy=.72*reach*np.sin(np.radians(yaw))
        err=.5*(at(x-xx,y-yy)+at(x+xx,y+yy))-at(x,y)
        clear&=abs(err)<.107*main
        for j in np.where(clear)[0]:
            exposureFactor=.95 if slope[i]>.062 else .76
            layer='ValleyScarp' if exposure[i]>.29 or slope[i]>.057 else 'WindShelf'
            if j==n-1 or j==0 or rng.random()<.23:layer='WashRidge'
            lift=exposureFactor*rng.uniform(.51,.93)
            selected.append((layer,x[j],y[j],yaw[j],length[j],rng.uniform(.78,1.6)*main,lift))
    lines.extend(selected)
    # Work from the lane edge, independent of the road's curvature. Windrows
    # and short gravel fans break off near elevated approaches and turnouts.
    for code in (1,2,3):
        route=spine[spine[:,0]==code]
        tangent=np.gradient(route[:,1:3],axis=0)
        az=np.arctan2(tangent[:,1],tangent[:,0])
        for side in (-1.,1.):
            for name,halfwidth,gap,rate in [('WindShelf',3.6,2.8,.19),('CrushedToe',1.35,.57,.31)]:
                loc=np.arange(len(route))
                belts=.51+.24*np.sin(.034*loc+code)+.31*np.cos(.088*loc*side+code*1.17)
                use=(rng.random(len(loc))<rate*belts)&(route[:,1]>765.)
                if code==3:use&=(route[:,1]>20316.)&(route[:,1]<20896.)&(side<0)
                n=use.sum()
                size=rng.uniform(.57,1.17,size=n)
                width=rng.uniform(.54,1.17,size=n)
                height=rng.uniform(.62,1.18,size=n)
                delta=(route[use,3]+gap+halfwidth*width+rng.uniform(.18,1.34,size=n))*side
                x=route[use,1]-np.sin(az[use])*delta
                y=route[use,2]+np.cos(az[use])*delta
                angle=np.degrees(az[use])+(180. if side>0 else 0.)+rng.uniform(-4.,4.,size=n)
                ok=(x<9730.)|(x>20316.)
                scatter(name,x[ok],y[ok],angle[ok],size[ok],width[ok],height[ok])
    # Small exposures within view of both carriage windows. Follow the
    # shoulder of the actual embankment, clear of the foundations.
    for centre,side,length in ((1820.,-1,21),(3250.,1,12),(4420.,1,15),(5780.,-1,17),
                               (7690.,-1,16),(8760.,1,20),(9550.,1,17),(9590.,-1,9)):
        a=np.arange(length)
        x=centre+(a-.5*length)*13.84
        y=rail(x)+side*(29.+np.sin(.414*a)*9.+rng.uniform(0.,6.,length))
        angle=np.degrees(np.arctan2(np.gradient(y),np.gradient(x)))+(180. if side>0 else 0.)
        scatter('WashRidge',x,y,angle,rng.uniform(.84,1.1,length),rng.uniform(.73,1.27,length),rng.uniform(.64,1.21,length))
    # Leave the four turnouts on line 2 clear, including the cut faces behind
    # each landing. Use the same crossfall normal as MeridianConnections.
    rim=spine[spine[:,0]==2]
    yards=[]
    for x,w,d in ((750.,64.,42.),(1088.,57.,42.),(8500.,57.,42.),(8708.,72.,48.)):
        i=np.argmin(abs(rim[:,1]-x))
        u=rim[i+1,1:3]-rim[i-1,1:3];u/=np.linalg.norm(u)
        v=np.array([-u[1],u[0]])
        yards.append((rim[i,1:3],u,v,w,d))
    def loading(x,y,r):
        if not (520.<x<1220. or 8250.<x<9080.):return False
        for c,u,v,w,d in yards:
            dx,dy=abs((np.array([x,y])-c)@u),-(np.array([x,y])-c)@v
            if dx<.5*w+r+5. and 24.-r<dy<35.+d+r:return True
            if dx<8.+r and 6.-r<dy<39.+r:return True
        return False
    small=dict(CrushedToe=5.2,ValleyScarp=14.4,WindShelf=11.3,WashRidge=13.9)
    lines=[row for row in lines if not loading(row[1],row[2],small[row[0]]*max(row[4],row[5]))]

    # High and low bluffs follow the same drainage. Break the skyline behind
    # the two roads first, then step down towards the railway and fan.
    # Each arc has a windward face, a gravelly toe and a feathered end.
    points=np.vstack([np.column_stack((np.arange(0.,10100.,4.),rail(np.arange(0.,10100.,4.)))),spine[:,1:3]])
    distance=cKDTree(points)
    limits={'OldDivide':(52.,28.,12.),'DarkParting':(36.,18.,6.8),'BraidedFan':(28.,15.,4.3)}
    def group(name,east,offset,heading,amount,scale,amplitude,wave,skew=.0):
        a,b,h=limits[name]
        yaw=np.radians(heading)
        for j in range(amount):
            t=j-(amount-1)*.5
            growth=.73+.31*np.cos(t/amount*5.72)+rng.uniform(-.132,.123)
            along=a*1.447*t*scale
            cross=amplitude*np.sin(t*.82+wave)
            x=east+along*np.cos(yaw)-cross*np.sin(yaw)
            y=rail(east)+offset+along*np.sin(yaw)+cross*np.cos(yaw)
            theta=yaw+np.arctan(amplitude*.82*np.cos(t*.82+wave)/(a*1.447*scale))+rng.uniform(-.135,.135)
            length=scale*rng.uniform(.84,1.19)
            breadth=scale*rng.uniform(.71,1.43)*(.54+.46*growth)
            lift=scale*growth*(rng.uniform(.789,1.115)+skew)
            radius=np.hypot(a*length,b*breadth)
            if x<474.+radius or x>9820.-radius:continue
            if distance.query([x,y])[0]<radius+19. or loading(x,y,radius):continue
            # Reject a convex saddle or hanging bank if the ground misses its
            # buried profile. The real relief is sampled again by the game.
            s,c=np.sin(theta),np.cos(theta)
            L=a*length;W=b*breadth
            u=np.array([-L,.0,L,-.694*L,.618*L,.0,.0])
            v=np.array([0.,.0,0.,.73*W,-.82*W,W,-W])
            residual=at(x+c*u-s*v,y+s*u+c*v)-at(np.array([x]),np.array([y]))[0]
            q,_,_,_=np.linalg.lstsq(np.column_stack((u,v)),residual,rcond=None)
            if abs(residual-u*q[0]-v*q[1]).max()>.31*h*lift:continue
            bearing=np.degrees(theta)+(180. if offset>0. else 0.)
            lines.append((name,x,y,bearing,length,breadth,lift))
    for east,y,heading,n,scale,wave in (
        (1441.,-825.,-16.,6,1.846,1.45),(2210.,851.,-17.,5,2.28,1.6),
        (3145.,-562.,-24.,6,1.422,.815),(3996.,-1588.,11.,10,2.548,3.91),
        (4829.,839.,6.,6,1.28,.4),(5525.,-695.,19.,7,1.985,1.78),
        (6294.,1442.,29.,8,2.01,1.7),(6834.,-677.,13.,7,1.59,1.21),
        (7134.,-1448.,22.,9,2.498,4.81),(7964.,854.,15.,7,1.811,3.64),
        (8861.,-884.,9.,10,2.22,2.47),(9450.,734.,-13.,6,1.43,.63)):
        group('OldDivide',east,y,heading,n,scale,54.,wave,.198)
        group('DarkParting',east-76.,y*.855,heading+9.,n+2,scale*.846,39.,wave-.417)
    for east,offset,heading,n,scale in ((763.,-113.,-11.,4,.81),(1086.,-124.,-9.,4,.73),
        (1803.,-91.,-4.,6,.866),(2410.,147.,-12.,7,1.1),(2860.,-128.,-11.,8,1.11),
        (3167.,-103.,-31.,3,.75),(4044.,-124.,8.,6,1.09),(4891.,214.,-23.,9,1.321),
        (5244.,-164.,47.,4,.88),(5410.,-74.,-13.,4,.705),(6280.,-126.,11.,7,.97),
        (6550.,-168.,22.,5,1.09),(6746.,-143.,-17.,6,1.02),(7173.,162.,9.,7,1.16),
        (8196.,138.,28.,6,.87),(8472.,-115.,2.,4,.99),(8873.,-87.,19.,5,.672),
        (9530.,208.,-5.,6,1.03)):
        wave=rng.uniform(0.,2.*np.pi)
        group('DarkParting',east,offset,heading,n,scale,18.,wave)
        group('BraidedFan',east+52.,offset*.681,heading-8.,n+1,scale*.749,11.,wave-.654)
    # Near the viaduct the northern high ground has eroded into two terraces.
    # Carry the two beds across the drainage but keep the crossing itself open.
    group('OldDivide',8856.,217.,-17.,6,1.26,31.,2.1,.23)
    group('DarkParting',8808.,144.,-14.,8,1.07,21.,1.95)
    group('BraidedFan',8738.,74.,3.,4,.805,6.,2.38)
    group('DarkParting',1661.,-84.,-17.,4,.953,9.,3.15)
    group('BraidedFan',1529.,-72.,13.,6,.708,19.,.544)
    group('OldDivide',1698.,-352.,-2.,5,1.439,64.,1.973,.37)
    group('BraidedFan',569.,-105.,7.,4,.655,15.,4.42)
    group('BraidedFan',967.,-62.,-8.,3,.721,8.,2.72)
    with (folder/'MeridianBanks.csv').open('w',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(('exposure','east_m','north_m','bearing_deg','length','breadth','lift'))
        for name,*row in lines:
            assert np.all(np.isfinite(row))
            assert abs(row[1]-rail(row[0]))>15.
            w.writerow([name]+[round(float(v),3) for v in row])
    from collections import Counter
    print('Installed exposures by grade',Counter(x[0] for x in lines))

if __name__=='__main__':
    generate()
