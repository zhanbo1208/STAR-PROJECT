"""Project the same bind weights through transforms captured by the Windows game.
All output in the car's frame, centimetres relative to the individual seat centre and floor.
"""
import sys,bpy,numpy as np,csv,json
from pathlib import Path
root=Path(__file__).resolve().parents[2]
out=root/'Build/Fieldwork'
filename=Path(sys.argv[sys.argv.index('--')+1])
rows=list(csv.DictReader(filename.open(encoding='utf-8-sig')))
seats=sorted(set((float(r['seat_x']),float(r['seat_y'])) for r in rows))
assert len(seats)==2,seats
bpy.ops.wm.open_mainfile(filepath=str(root/'ArtSource/Crew/Surveyor.blend'))
o=bpy.data.objects['Surveyor']
m=o.data
names=[g.name.lower() for g in o.vertex_groups]
bind=np.array([tuple(o.matrix_world@v.co) for v in m.vertices])*[100.,-100.,100.]
values=np.column_stack((bind,np.ones(len(bind))))
weights=np.array([(v.index,g.group,g.weight) for v in m.vertices for g in v.groups if g.weight>.00001])
ids=weights[:,0].astype(int);groups=weights[:,1].astype(int)
tot=np.bincount(ids,weights=weights[:,2],minlength=len(bind))
assert tot.min()>.993,tot.min()
slot=np.zeros(len(bind),int)
for p in m.polygons:slot[list(p.vertices)]=p.material_index
def in_mat(*terms):
    return np.isin(slot,[j for j,s in enumerate(m.materials) if any(k in s.name for k in terms)])
info={}
posed={}
for x,y in seats:
    transforms={r['bone'].lower():np.array([float(v) for v in list(r.values())[3:]]).reshape(3,4) for r in rows
        if float(r['seat_x'])==x and float(r['seat_y'])==y}
    assert not set(names[i] for i in set(groups))-set(transforms),names
    matrices=np.array([transforms.get(g,np.zeros((3,4))) for g in names])
    q=np.einsum('nij,nj->ni',matrices[groups],values[ids])*weights[:,2:]/tot[ids,None]
    points=np.zeros_like(bind)
    np.add.at(points,ids,q)
    points-=[465. if x>0 else -460.,y,129.]
    a,b,c=points.T
    tag='forward' if x>0 else 'aft'
    measurements={}
    def report(key,mask):
        if np.count_nonzero(mask)<1:return
        p=points[mask]
        measurements[key]=np.array([p.min(axis=0),p.max(axis=0),p[p[:,2].argmin()]]).round(3).tolist()
    report('all',a<300.)
    report('sole',in_mat('BootSole'))
    report('pack',in_mat('Fabric_PackCover','Fabric_FieldWeb','Filter_Fibre'))
    report('behind',(a<-16.) & (c>39.) & (abs(b)<29.))
    report('squab',(a>-25.)&(a<23.)&(abs(b)<23.) & (c>22.))
    report('packBase',in_mat('Fabric_PackCover')&(a>-31.))
    report('lamp',in_mat('Lamp_Lens'))
    for s in (-1,1):
        side='right' if s>0 else 'left'
        hand=in_mat('Fabric_GloveShell','Rubber_GripPad')&(s*b>12.)&(c>43.)
        report(side+'Glove',hand)
        report(side+'Contact',hand&(a>=-20.)&(a<=23.)&(abs(abs(b)-34.1)<3.3))
        report(side+'Elbow',(b*s>25.)&(c>66.)&(c<124.)&in_mat('SuitOuter','Convolute'))
    info[tag]=measurements
    print(tag,'squab bottom',measurements['squab'][-1],'pack min',measurements['pack'][0],
          'sole',measurements['sole'][-1],'contact',measurements.get('leftContact',[None])[-1])
    # Check each smooth part individually. A single BVH on the combined
    # upholstery and frame loses forbidden regions where the two touch.
    profile=[]
    for z0 in range(0,46,3):
        at=points[(c>=z0)&(c<z0+3.)&(abs(b)<26.)&(a>15.)]
        if len(at):profile.append([z0,round(float(at[:,0].min()),2)])
    measurements['leg_profile']=profile
    posed[tag]=(points.copy(),[465. if x>0 else -460.,y,129.])
from mathutils.bvhtree import BVHTree
from mathutils import Vector
bpy.ops.wm.open_mainfile(filepath=str(root/'ArtSource/FieldService/MeridianExpress.blend'))
targets={'Floor anchor','Swept chair support','Isolation block','Seat pan shell','Squab','Cushion bolster','Rolled piping',
    'Recessed pack pan','Recess lining','Lumbar support','Shoulder cheek','Support bumper','Stretcher bracket',
    'Heel buffer','Full length grip','Roller cap','Chair hinge','Hinge cap','Backrest grab leg',
    'Elbow pad','Armrest mounting','Upholstery welt','Backrest handhold','Window sill'}
for tag,(points,seat) in posed.items():
    checks={}
    for obj in bpy.data.collections['Carriage and running gear'].objects:
        key=obj.name.split('.')[0]
        if key not in targets:continue
        coords=np.array([tuple(obj.matrix_world@v.co) for v in obj.data.vertices])*[100.,-100.,100.]-seat
        lo=coords.min(axis=0);hi=coords.max(axis=0)
        if lo[0]>75 or hi[0]<-80 or lo[1]>75 or hi[1]<-75:continue
        samples=points[((points>lo-1.5)&(points<hi+1.5)).all(axis=1)]
        if not len(samples):continue
        mesh=BVHTree.FromPolygons(coords,[list(p.vertices)[::-1] for p in obj.data.polygons])
        nearest=999.
        for p in samples:
            q=Vector(p)
            hit,normal,_,dist=mesh.find_nearest(q)
            if hit is not None:
                signed=-dist if (q-hit).dot(normal)<0 else dist
                if signed<nearest:
                    nearest=signed
                    where=p
        if nearest<999.:
            checks[obj.name]=[round(nearest,3),*where.round(2).tolist()]
    info[tag]['fittings']=checks
    print(tag,'skin to seat',checks,info[tag]['leg_profile'])
(out/'Evidence/After/SeatFit.json').write_text(json.dumps(info,indent=1)+'\n')
