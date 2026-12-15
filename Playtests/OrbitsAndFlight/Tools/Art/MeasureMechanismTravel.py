"""Use the actual component poses from StarProject.Flight.UndercarriageTravel.
Measure the visual surface intersections of moving components, in ship cm.
Overlapping triangle pairs include pivot hardware, seals and planted fasteners.
This is a contact map for visual inspection. It does not modify collision.
"""
from pathlib import Path
from mathutils import Quaternion
from mathutils.bvhtree import BVHTree
from collections import Counter,defaultdict
import csv, json, sys, runpy
import bpy, numpy as np

root=Path(__file__).resolve().parents[2]/'ArtSource'
args=sys.argv[sys.argv.index('--')+1:]
source,out=map(Path,args[:2])
stride=int(args[2]) if len(args)>2 else 1
rows=defaultdict(dict)
for row in csv.DictReader(source.open(encoding='utf-8-sig')):
    rows[int(row['sample'])][row['name']]=row
assert len(rows)==201 and len(rows[0]) in (28,45) and all(len(v)==len(rows[0]) for v in rows.values())
extra=len(rows[0])==45
if '--proposal' in args:
    sys.dont_write_bytecode=True
    sys.argv=['blender','--','--check-source']
    env=runpy.run_path(str(root/'CrewCabin/BuildCabin.py'))
fixed=['CrewFuselage','CrewInterior','PressureCollar']
models=set(row['mesh'] for row in rows[0].values())|set(fixed)
names=list(rows[0])
legs=[section+s for section in ['NosePort','NoseStarboard','AftPort','AftStarboard'] for s in ['Leg','Shoe','Pad']]
bays=[f'GearBay{i}' for i in range(20 if extra else 4)]
stairs=['UpperStair','LowerStair','UpperStairRail','LowerStairRail','StairCassetteDoor']
if extra:stairs.insert(-1,'TelescopingStairCassette')
controls=['CrewStick','CrewThrottle','CrewLiftLever','CrewPedalR','CrewPedalL']
hatch=['PressureHatch','LatchSpindle']
assert set(names)==set(legs+bays+stairs+controls+hatch)
triangles={}
shapes={}
materials={}
def read_mesh(k):
    obj=bpy.data.objects.get(k)
    if not obj:
        path=next(p for folder in ('FlightMechanisms','FieldService','CrewCabin') for p in [root/folder/(k+'.fbx')] if p.is_file())
        bpy.ops.object.select_all(action='DESELECT')
        bpy.ops.wm.fbx_import(filepath=str(path))
        pieces=[p for p in bpy.context.selected_objects if p.type=='MESH' and not p.name.startswith('UCX_')]
        bpy.ops.object.select_all(action='DESELECT')
        obj=pieces[0]
        bpy.context.view_layer.objects.active=obj
        for p in pieces:p.select_set(True)
        if len(pieces)>1:bpy.ops.object.join()
        bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    m=obj.data
    m.calc_loop_triangles()
    indices=np.empty((len(m.loop_triangles),3),np.int32)
    m.loop_triangles.foreach_get('vertices',indices.ravel())
    pts=np.empty((len(m.vertices),3),'f')
    m.vertices.foreach_get('co',pts.ravel())
    mat=np.empty(len(indices),'i')
    m.loop_triangles.foreach_get('material_index',mat)
    materials[k]=np.asarray([s.name.split('.')[0] for s in m.materials])[mat]
    shapes[k]=pts*[100.,-100.,100.]
    triangles[k]=indices.tolist()
for m in sorted(models):read_mesh(m)
owners={}
if '--proposal' in args:
    group={'CrewFuselage':env['shell'],'CrewInterior':env['interior']}
    for name,rail,flight in (('CrewStairHead','CrewUpperRail','upper'),('CrewStairFoot','CrewLowerRail','lower')):
        group[name]=[o for o in env[flight] if env['base'](o) not in env['rail_parts']]
        group[rail]=[o for o in env[flight] if env['base'](o) in env['rail_parts']]
    def faces(objs):
        for obj in objs:
            me=obj.data
            me.calc_loop_triangles()
            count=sum(t.area>=1.e-11 for t in me.loop_triangles)
            if count:yield np.repeat(np.array([obj.name.split('.')[0]],object),count)
    for name,objs in group.items():
        owners[name]=np.concatenate(list(faces(objs)))
        assert len(owners[name])==len(triangles[name]),(name,len(owners[name]),len(triangles[name]))
    pieces=np.concatenate(list(faces(env['deployed_legs'])))
    offset=0
    for suffix,_,_ in env['LaunchModel'].LandingGear.stations():
        for part in ('Leg','Shoe','Pad'):
            name=suffix+part
            owners[name]=pieces[offset:offset+len(triangles[name])]
            offset+=len(triangles[name])
    assert offset==len(pieces)

def frame(k,p):
    return (k,p,p.min(0),p.max(0),None)
def tree(v):
    k,p,a,b,t=v
    if t is None:t=BVHTree.FromPolygons(p.tolist(),triangles[k],all_triangles=True)
    return k,p,a,b,t
locked={m:tree(frame(m,shapes[m])) for m in fixed}
def position(row):
    k=row['mesh']
    def values(seq):return [float(row[i]) for i in seq.split()]
    q=Quaternion(values('qw qx qy qz'))
    local=shapes[k]*values('sx sy sz')
    return frame(k,local@np.array(q.to_matrix()).T+values('x y z'))
marks=defaultdict(list)
tested=0
def compare(current,a,b):
    global tested
    tested+=1
    left,right=current[a],current[b]
    if np.any(left[2]>right[3]) or np.any(right[2]>left[3]):return
    current[a]=u=tree(left);current[b]=v=tree(right)
    cross=u[-1].overlap(v[-1])
    if not cross:return
    mark=marks[a+' / '+b]
    if owners:
        left=owners.get(u[0],materials[u[0]])
        right=owners.get(v[0],materials[v[0]])
        for x,y in set((left[p],right[q]) for p,q in cross):
            details[a+' / '+b][str(x)+' + '+str(y)].append(i)
    mark.append((i,len(cross)))
    if len(cross)>peak.get(a+' / '+b,{}).get('pairs',0):
        ix,iy=np.asarray(cross).T
        cloud=u[1][np.asarray(triangles[u[0]],dtype=np.int32)[np.unique(ix)]].reshape((-1,3))
        peak[a+' / '+b]=dict(sample=i,pairs=len(cross),min_cm=cloud.min(0).round(2).tolist(),
            max_cm=cloud.max(0).round(2).tolist(),left=Counter(materials[u[0]][ix]),right=Counter(materials[v[0]][iy]))
peak={}
details=defaultdict(lambda:defaultdict(list))
for i in range(0,201,stride):
    current={**locked,**{k:position(row) for k,row in rows[i].items()}}
    if i<=50:
        for a in hatch:
            for b in fixed+stairs:compare(current,a,b)
    if i<=100:
        for a in stairs:
            for b in fixed+legs+bays:compare(current,a,b)
        for a in stairs[:-1]:compare(current,a,stairs[-1])
        for a in stairs[:2]:
            for b in stairs[2:4]:compare(current,a,b)
        compare(current,'LowerStair','UpperStair')
        compare(current,'LowerStairRail','UpperStairRail')
        if extra:
            for s in stairs[:4]:compare(current,'TelescopingStairCassette',s)
    if i>=100:
        for a in legs+bays:
            for b in fixed[:2]+stairs:compare(current,a,b)
        for a in legs:
            for b in bays:compare(current,a,b)
        for j,a in enumerate(bays):
            for b in bays[:j]:compare(current,a,b)
        for j,a in enumerate(legs):
            for b in legs[:j]:compare(current,a,b)
    for j,a in enumerate(controls):
        for b in fixed[:2]+controls[:j]:compare(current,a,b)
for k,v in sorted(marks.items()):
    steps=[i for i,_ in v]
    spans=[]
    for i in steps:
        if spans and i==spans[-1][1]+stride:spans[-1][1]=i
        else:spans.append([i,i])
    peak[k]['intervals']=spans
    print(k,spans[:6],peak[k]['pairs'])
bounds={m:np.r_[(p.max(0)+p.min(0))*.5,(p.max(0)-p.min(0))*.5].round(4).tolist() for m,p in shapes.items()}
report=dict(centres_and_radii_cm=bounds,sources=details,samples=len(range(0,201,stride)),comparisons=tested,contacts=peak)
out.write_text(json.dumps(report,indent=1)+'\n')
print('Intersecting moving interfaces',len(peak),'/',tested)
