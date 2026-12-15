"""Plan-space SAT of service yards, cut slopes and utility reservations."""
from pathlib import Path
import csv,json,re
from math import cos,sin,radians
import numpy as np
from scipy.spatial import cKDTree

base=Path(__file__).resolve().parents[2]
content=base/'Content/SurveyData'
models=base/'ArtSource/Fieldwork'
def mounts(name):return json.loads((models/name/'Measurements.json').read_text())['files']
def rectangle(at,angle,half):
    u=np.array([np.cos(angle),np.sin(angle)])
    return np.r_[at,u,half]
def envelopes(rows):
    # Longitudinal axis and two half lengths.
    d=rows[:,2:4]-rows[:,:2]
    span=np.linalg.norm(d,axis=1)
    assert np.min(span)>0.
    mid=(rows[:,2:4]+rows[:,:2])*.5
    return np.column_stack([mid,d/span[:,None],span*.5,rows[:,4]*.5])
def gap(obj,street):
    p,u=obj[:2],obj[2:4]
    v=np.array([-u[1],u[0]])
    w=street[:,2:4]
    z=np.column_stack([-w[:,1],w[:,0]])
    spans=[]
    for axis in (u,v,w,z):
        radius=(obj[4]*abs(np.sum(u*axis,axis=-1))+obj[5]*abs(np.sum(v*axis,axis=-1))+
                street[:,4]*abs(np.sum(w*axis,axis=-1))+street[:,5]*abs(np.sum(z*axis,axis=-1)))
        spans.append(abs(np.sum((street[:,:2]-p)*axis,axis=-1))-radius)
    return np.max(spans,axis=0)
def verify(objects,street,same=False):
    lookup=cKDTree(street[:,:2])
    gap_min=np.inf
    j_min=-1;i_min=-1
    # Seed an upper bound from the closest pair of centres. A competing
    # maximum separating gap must fit along both axes of the first OBB.
    objects=np.asarray(objects)
    dist,idx=lookup.query(objects[:,:2],k=2 if same else 1)
    if same:dist,idx=dist[:,1],idx[:,1]
    i=int(np.argmin(dist))
    j=int(idx[i])
    i_min,j_min=min(i,j) if same else i,max(i,j) if same else j
    gap_min=float(gap(objects[i],street[[j]])[0])
    radius=np.hypot(street[:,4],street[:,5]).max()
    for i,obj in enumerate(objects):
        near=lookup.query_ball_point(obj[:2],np.hypot(*obj[4:])+np.sqrt(2.)*(radius+max(gap_min,0.)))
        if same:near=[j for j in near if j>i]
        if not near:continue
        answer=gap(obj,street[near])
        j=np.argmin(answer)
        if answer[j]<gap_min:
            i_min=i;j_min=near[j];gap_min=float(answer[j])
    return dict(separation_m=round(gap_min,4),first=i_min,second=j_min)

def check():
    route=np.loadtxt(content/'MeridianConnections.csv',delimiter=',',skiprows=1)
    legs=route[:-1,0]==route[1:,0]
    branches=np.column_stack([route[:-1,1:3],route[1:,1:3],
        2.*np.where(route[1:,0]==5,4.,np.maximum(route[1:,3],route[:-1,3]))])[legs]
    trunk=envelopes(branches)
    index=list(csv.reader((content/'MeridianDistricts.csv').open()))[1:]
    district=np.array([list(map(float,s[1:6])) for s in index if s[0]=='R'])
    district[:,[0,2]]+=15000.
    lots=np.array([rectangle([float(s[1])+15000.,float(s[2])],radians(float(s[5])),
        [.5*float(s[3]),.5*float(s[4])]) for s in index if s[0]=='P'])
    roads=np.vstack([trunk,envelopes(district)])
    centre=np.linspace(74.,15000.,603)
    stops=np.column_stack((centre,-660.*np.sin(np.pi*np.clip((centre-220.)/9400.,0.,1.))**2))
    tracks=envelopes(np.column_stack([stops[:-1],stops[1:],np.full(602,12.)]))
    library=mounts('Basin')
    geology=[]
    for label,*record in list(csv.reader((content/'MeridianBanks.csv').open()))[1:]:
        e,n,h,w,d,_=map(float,record)
        lo,hi=(np.array(library[label+'.fbx'][item]) for item in ('min_m','max_m'))
        extent=(hi-lo)[:2]*.5*[w,d]
        c,s=cos(radians(h)),sin(radians(h))
        at=np.array([e,n])+np.array([[c,-s],[s,c]])@((lo+hi)[:2]*.5*[w,-d])
        geology.append(rectangle(at,radians(h),extent))
    shop=[]
    cpp=(base/'Source/StarProject/CivilArchitecture.cpp').read_text(encoding='utf-8')
    for x,side,k in re.findall(r'\{(-?[\d.]+),(-?1\.),(Wash|Post|Turnaround)\}',cpp):
        width={'Wash':16.3,'Post':14.3,'Turnaround':11.25}[k]
        shop.append(rectangle([float(x)+15000.,float(side)*111.],0.,[width*.5,7.61]))
    assert len(shop)==27
    shop=np.array(shop)
    results={'terraces':len(shop),'banks':len(geology),'parcels':len(lots),
        'shop_to_shop':verify(shop,shop,True),'shop_to_lane':verify(shop,roads),
        'shop_to_parcel':verify(shop,lots),'bank_to_lane':verify(geology,roads),
        'bank_to_rail_reservation':verify(geology,tracks),'bank_to_parcel':verify(geology,lots)}
    print(results)
    assert all(v['separation_m']>0 for v in results.values() if isinstance(v,dict))
    destination=base/'Build/Fieldwork/Evidence/After/MeridianMargins.json'
    destination.parent.mkdir(parents=True,exist_ok=True)
    destination.write_text(json.dumps(results,indent=1,allow_nan=False)+'\n')
if __name__=='__main__':check()
