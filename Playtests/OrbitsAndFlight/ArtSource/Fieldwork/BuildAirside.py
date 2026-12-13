"""A south service lane on the measured Meridian ground and a tapered apron shoulder."""
from pathlib import Path
import math,random,sys,json
import numpy as np
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *
begin('Airside')
rng=random.Random(281)
tarmac,gravel='HaulLane','DustShoulder'
stone,steel,teal,ochre,nickel='CastAggregate','MillSteel','GalleryTeal','CraneOchre','BrushedNickel'
slot(tarmac,'/Game/Survey/Fieldwork/M_HaulLane',(.092,.082,.073))
slot(gravel,'/Game/Survey/Fieldwork/M_DustShoulder',(.193,.128,.093))
with np.load(BASE/'ApronGrade.npz') as data:
    H=data['grade_m'].astype(float)
    X=data['east_m']
    Y=data['north_m']
def level(x,y):
    u=(x-X[0])/(X[1]-X[0]);v=(y-Y[0])/(Y[1]-Y[0])
    i,j=math.floor(u),math.floor(v)
    assert 0<=i<len(X)-1 and 0<=j<len(Y)-1
    a,b=u-i,v-j
    return float((H[j,i]*(1-a)+H[j,i+1]*a)*(1-b)+(H[j+1,i]*(1-a)+H[j+1,i+1]*a)*b)

def strip(label,rows,mat):
    # Each station is a row of (east,north,height,chainage,offset). A buried
    # return closes the bedding and makes the shoulder stable in grazing light.
    w=len(rows[0]);n=len(rows);N=w*n
    points=[(x,-y,z-h) for h in (0.,.285) for row in rows for x,y,z,u,v in row]
    triangles=[]
    for j in range(n-1):
        for i in range(w-1):
            a=j*w+i
            triangles.extend([(a,a+1,a+w+1),(a,a+w+1,a+w),
                              (N+a,N+a+w,N+a+w+1),(N+a,N+a+w+1,N+a+1)])
    ring=list(range(w))+list(range(w*2-1,N,w))+list(range(N-2,N-w-1,-1))+list(range(N-w*2,0,-w))
    for a,b in zip(ring,ring[1:]+ring[:1]):triangles.append((a,b,N+b,N+a))
    o=shop.object_from_faces(label,points,triangles,mat)
    m=o.data
    uv=m.uv_layers.active
    for p in m.polygons:
        if all(i<N for i in p.vertices):
            for k in p.loop_indices:
                j,i=divmod(m.loops[k].vertex_index,w)
                u,v=rows[j][i][3:];uv.uv[k].vector=u,1.-v
    return o

part('PortShoulder')
rows=[]
for j in range(65):
    y=-90.5+j*(181./64)
    drift=.67*sin(y*.17)+.26*sin(y*.71)
    width=7.8+drift+1.34*sin(y*.06)+rng.uniform(-.56,.56)
    row=[]
    for k,(x,z) in enumerate([(-42.97,.194),(-43.45,.184),(-44.32,.089),(-45.28,.052),
                              (-46.69+.25*drift,.027),(-43.-width,-.033)]):
        if k>=2:z+=level(x,y)+rng.uniform(-.012,.012)
        row.append((x,y,z,x,y))
    rows.append(row)
strip('Compacted gravel fan',rows,gravel)
close()

part('ServiceLane')
path=[]
for j in range(53):
    t=j/52.
    drift=max(0.,min(1.,(t-.024)*3.90))
    x=21.174-13.674*drift*drift*(3.-2.*drift)
    y=-95.98-201.52*t
    path.append((x,y))
# Radius 11.5 metres between the raised freight stands and repair shed.
for j in range(1,14):
    a=pi*.5*j/13.
    path.append((-4.+11.5*cos(a),-297.5-11.5*sin(a)))
for j in range(1,41):path.append((-4.-j*4.,-309.))
D=0.;stats=[]
lanes=[]
for j,(x,y) in enumerate(path):
    if j:D+=math.dist(path[j-1],path[j])
    tangent=(Vector(path[min(j+1,len(path)-1)])-Vector(path[max(j-1,0)])).normalized()
    if j==0:tangent=Vector((0.,-1.))
    row=[]
    for t in (-5.42,-4.22,-3.9,0.,3.9,4.22,5.42):
        ex=x-t*tangent.y;no=y+t*tangent.x
        assert no>-314.5
        if -303.25<no<-100.9:assert ex>-2.54,(ex,no)
        if ex<-3.04:assert no<-303.23
        bed=level(ex,no)
        h=bed+.054-.0064*abs(t)
        if abs(t)>4.26:h=bed-.035
        h+=max(0.,1.-D/8.)*(.204-h)
        if j>len(path)-4:h-=.115*(j-len(path)+4)/3.
        row.append((ex,no,h,D,t))
        if t==0:stats.append((x,y,h,D))
    lanes.append(row)
strip('Crossfall',lanes,tarmac)
close()
report=dict(stations=len(path),width_m=8.44,south_wall_clearance_m=-303.14-max(k[1] for r in lanes for k in r if k[0]<-3.04),
            length_m=D,grade=max(abs(b[2]-a[2])/(b[3]-a[3]) for a,b in zip(stats,stats[1:])),anchors=stats)
print('Service lane',len(path),D,report['grade'],report['south_wall_clearance_m'])

part('AirsideGravel')
for i in range(41):
    x=rng.uniform(-47.94,-44.83);y=rng.uniform(-3.35,3.35)
    for j in range(rng.choice([1,2,2,4])):
        w=rng.uniform(.029,.131)
        a=x+rng.uniform(-.35,.35);b=y+rng.uniform(-.41,.41)
        # Sink the foot through the lowest bedding level at every instance.
        # Large chips can protrude while fine shards collect in the shoulder.
        z=float(np.interp(a,[-48.5,-46.69,-45.28,-44.32],[.009,.021,.044,.079]))
        sides=rng.choice((5,6,7))
        ring=[(w*cos(k*tau/sides)*rng.uniform(.68,1.18),.76*w*sin(k*tau/sides)*rng.uniform(.77,1.17)) for k in range(sides)]
        shop.loft('Crushed brick',[[ (a+dx*s+w*slip,b+dy*s,z+h*w) for dx,dy in ring]
            for h,s,slip in ((-1.65,.71,-.14),(-.07,1.,0.),(.27,.63,.12),(.41,.31,.14))],rng.choice((stone,'Refractory','ApronGrit')))
close()

part('SignalVerge')
box('Drain-side concrete seat',(0.,0.,.114),(.458,.556,.228),stone,.034)
box('Steel crash collar',(0.,0.,.268),(.286,.358,.133),steel,.025)
box('Reflector blade',(0.,0.,.669),(.101,.189,.828),teal,.023)
for z in (.941,1.033):
    box('Sight band',(0.,0.,z),(.116,.202,.049),ochre,.009)
box('Top cap',(0.,0.,1.091),(.125,.213,.035),nickel,.008)
close()
finish()
(BASE/'Airside/Alignment.json').write_text(json.dumps(report,indent=1)+'\n')
