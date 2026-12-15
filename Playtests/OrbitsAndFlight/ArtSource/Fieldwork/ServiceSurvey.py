"""Service road and covered conveyor stations in Meridian's local frame.
Run after CityPlan.py. All chainages and offsets are in metres.
"""
import csv
from collections import Counter
from pathlib import Path
import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

here=Path(__file__).resolve().parent
out=here.parents[1]/'Content/SurveyData'
h=np.load(here/'ValleyGrade.npz')['radial_mm'].astype('f')*.001

def grade(x,y):
    return map_coordinates(h,[(y+8192.)/32.,(x+4096.)/32.],order=1)-(x*x+y*y)/3000000.

def chain(control,step):
    # Sample at constant distance, independent of tangent or bend.
    table=np.asarray(control)
    x=np.linspace(table[0,0],table[-1,0],max(128,int((table[-1,0]-table[0,0])/2)))
    curve=PchipInterpolator(*table.T)
    y=curve(x)
    distances=np.r_[0.,np.cumsum(np.hypot(np.diff(x),np.diff(y)))]
    s=np.linspace(0.,distances[-1],round(distances[-1]/step)+1)
    east=np.interp(s,distances,x)
    north=curve(east)
    z=grade(east,north)
    slope=np.max(np.abs(np.diff(z)/np.diff(s)))
    print('Link',control[0],control[-1],'length %.2f maximum grade %.2f%%'%(s[-1],100*slope))
    assert slope<.064
    return np.stack([east,north],axis=-1)

def links_and_tips(sheet):
    # Determine genuine ends with a segment-distance test including tees.
    p=sheet[:,:2]
    v=sheet[:,2:4]-p
    spans=np.linalg.norm(v,axis=1)
    assert np.min(spans)>.02
    centres=p+v*.5
    radius=max(spans*.5)+30.
    search=cKDTree(centres)
    ends=[]
    links=[]
    for i in range(len(sheet)):
        for at,direction in ((p[i],-1),(p[i]+v[i],1)):
            near=np.asarray(search.query_ball_point(at,radius))
            near=near[near!=i]
            if len(near):
                d=at-p[near]
                a=np.clip(np.sum(d*v[near],axis=1)/spans[near]**2,0,1)
                sep=np.linalg.norm(d-v[near]*a[:,None],axis=1)
                touch=near[sep<.5*(sheet[near,4]+sheet[i,4])+.13]
                links.extend((i,int(j)) for j in touch)
                if len(touch):continue
            ends.append((at,direction*v[i]/spans[i],sheet[i,4]))
    graph=coo_matrix((np.ones(len(links)),np.asarray(links).T),shape=(len(sheet),)*2)
    n,classes=connected_components(graph,directed=False)
    return classes,ends

def through(routes,lots):
    """Connect outer fronts to their side's continuous collector, leaving
    clear sight through the rail cut. Discard survey stubs without leases."""
    blocks=np.asarray(lots)
    azimuth=np.radians(blocks[:,4])
    u=np.stack([np.cos(azimuth),np.sin(azimuth)],axis=1)
    v=np.stack([-u[:,1],u[:,0]],axis=1)
    half=blocks[:,2:4]*.5
    gates=[blocks[:,:2]+v*half[:,1,None]*sign for sign in (-1.,1.)]
    def front(sheet):
        p=sheet[:,:2]
        d=sheet[:,2:4]-p
        span2=np.sum(d*d,axis=1)
        mid=cKDTree(p+.5*d)
        ends=[]
        for q in gates:
            near=mid.query(q,12)[1]
            delta=q[:,None,:]-p[near]
            a=np.clip(np.sum(delta*d[near],axis=2)/span2[near],0.,1.)
            offset=np.linalg.norm(delta-d[near]*a[:,:,None],axis=2)
            idx=np.argmin(offset,axis=1)
            ends.append((offset[np.arange(len(idx)),idx],near[np.arange(len(idx)),idx]))
        return np.where(ends[0][0]<ends[1][0],ends[0][1],ends[1][1]),np.minimum(ends[0][0],ends[1][0])
    def across(a,b,w):
        if min(abs(a[1]),abs(b[1]))<92. or a[1]*b[1]<=0.:return False
        if a[1]>0 and min(abs(a[0]),abs(b[0]))<112. and min(a[1],b[1])<115.:return False
        length=np.linalg.norm(a-b)
        diff=(a+b)*.5-blocks[:,:2]
        k=(b-a)/length
        t=np.array([-k[1],k[0]])
        left=np.ones(len(diff),bool)
        for axis in (k,t,u,v):
            reach=np.abs(np.sum(u*axis,axis=1))
            extent=half[:,0]*reach+half[:,1]*np.abs(np.sum(v*axis,axis=1))
            clip=extent+.5*length*np.abs(np.sum(axis*k,axis=-1))+.5*w*np.abs(np.sum(axis*t,axis=-1))
            left&=np.abs(np.sum(diff*axis,axis=1))<clip+.12
        return not np.any(left)
    sheet=np.asarray(routes)
    classes,_=links_and_tips(sheet)
    size=np.bincount(classes)
    near=np.where(size[classes]>90)[0]
    _,dist=front(sheet[near])
    keep=(size[classes]>90)|(sheet[:,4]==17.)
    if dist.max()>35.:
        required=front(sheet)[0][dist>35.]
        keep|=np.isin(classes,classes[required])
    sheet=sheet[keep]
    joins=0
    for step in range(70):
        classes,_=links_and_tips(sheet)
        size=np.bincount(classes)
        if len(size)<=2:break
        choose=int(np.argmin(size))
        places=np.vstack([sheet[:,:2],sheet[:,2:4]])
        labels=np.r_[classes,classes]
        src=places[labels==choose]
        other=places[labels!=choose]
        dist,idx=cKDTree(other).query(src,44)
        for key in np.argsort(dist.ravel()):
            i,j=np.unravel_index(key,idx.shape)
            a,b=src[i],other[idx[i,j]]
            if not across(a,b,7.4):continue
            n=max(1,round(dist[i,j]/80.))
            joints=np.linspace(a,b,n+1).round(3)
            sheet=np.vstack([sheet,np.column_stack([joints[:-1],joints[1:],np.full(n,7.4)])])
            joins+=1
            break
        else:raise ValueError(('No frontage link',src[0],len(src)))
    assert len(size)==2 and min(size)>1800 and front(sheet)[1].max()<35.
    print('Connected',joins,'missing access links,',len(routes)-keep.sum(),'unused survey segments removed.')
    return [tuple(p) for p in sheet.tolist()]

def network():
    sheet=np.array([list(map(float,row[1:])) for row in csv.reader((out/'MeridianDistricts.csv').read_text().splitlines()) if row[0]=='R'])
    survey=[]
    def link(code,points,width):
        for (x,y) in points:survey.append((code,round(float(x),3),round(float(y),3),round(float(width),3)))
    # A pair of distinct grades on opposite sides of the 15.043 km express.
    road=[(-19.,103.),(24.,113.),(58.,116.),(300.,174.),(1660.,360.),(3650.,-38.),(5120.,-155.),
          (6900.,63.),(8320.,363.),(9840.,93.),(10140.,93.)]
    way=[(-19.,-103.),(26.,-113.),(58.,-116.),(320.,-183.),(1390.,-264.),(3210.,-696.),(5480.,-884.),
         (6660.,-786.),(7960.,-492.),(9360.,-185.),(9960.,-93.),(10140.,-93.)]
    for j,ctrl in enumerate((road,way),1):
        run=chain(ctrl,8.)
        x,y=run.T
        clearance=np.abs(y+660.*np.sin(np.pi*np.clip((x-220.)/9400.,0.,1.))**2)
        assert np.min(clearance)>88.
        link(j,run,9.2 if j==1 else 7.6)
    # The belt feeds a separation plant. A separate route reaches both
    # entrances and joins the line at the rear of the quarry service yard.
    quarry=[(19850.,93.),(20042.,93.),(20380.,326.),(20730.,905.),(20940.,1190.),(21090.,1260.)]
    link(3,chain(quarry,7.),8.5)
    link(4,chain([(19850.,-93.),(19980.,-93.),(20088.,-66.),(20178.,45.),(20243.,201.)],7.),6.2)
    # Parallel stations keep the pier line clear of the road verge.
    centre=chain([(20018.,140.),(20042.,140.),(20380.,373.),(20730.,952.),(20940.,1237.),(21021.,1276.)],32.)
    link(5,centre,0.)
    m=0
    classes,tips=links_and_tips(sheet)
    print('Surveyed network',Counter(classes),'tips',len(tips))
    assert len(set(classes))==2
    for at,direction,width in tips:
        x,y=at
        if abs(y) in (93.,) and (abs(x)>4700. or abs(x)<122.):continue
        # The turning bay grows from the road end, without widening into a
        # neighbouring lot. The taper joins the road at its actual tangent.
        if np.linalg.norm(direction)<.98:continue
        r=min(18.8,max(8.,width*.92))
        run=np.array([at-1.1*direction,at,at+r*.73*direction,at+1.4*r*direction,at+1.7*r*direction])
        if np.min(abs(run[:,1]))<107.:continue
        m+=1
        for p,w in zip(run,[.5*width,.5*width,.92*r,.82*r,.24*r]):
            link(10+m,[p+np.array([15000.,0.])],w)
    print('Turning bays',m,'survey stations',len(survey))
    with (out/'MeridianConnections.csv').open('w',newline='',encoding='ascii') as f:
        c=csv.writer(f,lineterminator='\n')
        c.writerow(['alignment','east_m','north_m','half_width_m'])
        c.writerows(survey)

if __name__=='__main__':network()
