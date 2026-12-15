"""Measure launch frames in the Unreal convention. The scratch arrays feed the linkage solver."""
from pathlib import Path
import bpy, numpy as np, os,sys,json
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import itertools
source=Path(__file__).resolve().parents[2]/'ArtSource'
out=Path(os.environ.get('FIELDWORK_EVIDENCE',str(source.parent/'Build/Fieldwork/Evidence')))
scratch=Path(os.environ.get('FIELDWORK_SCRATCH',str(out.parent/'_work')))
before='--old' in sys.argv

def vertices(obj):
    m=obj.data
    p=np.empty((len(m.vertices),3),'f')
    m.vertices.foreach_get('co',p.ravel())
    return p*[100.,-100.,100.]
def surface(obj):
    m=obj.data
    m.calc_loop_triangles()
    t=np.empty((len(m.loop_triangles),3),np.int32)
    m.loop_triangles.foreach_get('vertices',t.ravel())
    return BVHTree.FromPolygons(vertices(obj).tolist(),t.tolist(),all_triangles=True)
ship=bpy.data.objects['CrewFuselage']
shell=surface(ship)
X=[-690,-640,-615,-600,-576,-540,-500,-460,-425,-390,-363,-338,-310,-281,-239,-194,-154,
   -108,-76,-38,0,30,50,88,118,135,156,180,207,232,255,279,314]
Y=[0.,8.,25.,46.,61.,76.,91.,108.,117.,126.,136.,145.,155.,165.,175.,185.]
def underside(x,y):
    q=shell.ray_cast(Vector((x,y,-260.)),Vector((0,0,1)),260.)[0]
    return None if q is None else round(q.z,2)
rows=[[x]+[underside(x,y) for y in Y] for x in X]
shapes={}
for prefix in ('NosePort','AftPort','AftStarboard','NoseStarboard'):
    for part in ('Shoe','Pad','Leg'):
        shapes[prefix+part]=vertices(bpy.data.objects[prefix+part])
for part in ('CrewStairHead','CrewStairFoot','CrewUpperRail','CrewLowerRail','CrewHatch','CrewHandle'):
    shapes[part]=vertices(bpy.data.objects[part])
for part in ('GearWellDoor','StairBayDoor'):
    bpy.ops.object.select_all(action='DESELECT')
    bpy.ops.wm.fbx_import(filepath=str(source/'FlightMechanisms'/(part+'.fbx')))
    o,=[p for p in bpy.context.selected_objects if p.type=='MESH']
    bpy.context.view_layer.objects.active=o
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    shapes[part]=vertices(o)
groups={k:[v.min(0).round(3).tolist(),v.max(0).round(3).tolist()] for k,v in shapes.items()}
report=dict(axes='centimetres, +X bow, +Y boarding, +Z up',northings=Y,keel=rows,mesh_bounds=groups)
(out/('Recovery' if before else 'After')/'KeelProfiles.json').write_text(json.dumps(report,indent=1)+'\n')
if '--links' in sys.argv:np.savez_compressed(scratch/'keel.npz',**{k:np.unique(v.round(4),axis=0) for k,v in shapes.items()})
print(len(rows)*len(Y),'stations',len(shapes),'meshes')
