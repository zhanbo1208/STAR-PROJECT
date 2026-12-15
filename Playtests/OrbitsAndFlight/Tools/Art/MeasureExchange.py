"""Measure local contact points using the same pivots and yaw as ASurveySettlement."""
from pathlib import Path
import bpy,sys,json,os,numpy as np
from mathutils import Vector
root=Path(__file__).resolve().parents[2]
out=root/'Build/Fieldwork/Evidence/Recovery'
data={}
def read(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.fbx_import(filepath=str(root/'ArtSource'/(path+'.fbx')))
    result={}
    for o in list(bpy.context.scene.objects):
        if o.type!='MESH' or o.name.startswith('UCX_'):continue
        v=np.array([tuple(o.matrix_world@p.co) for p in o.data.vertices])
        v[:,1]*=-1.
        for i,slot in enumerate(o.data.materials):
            ids=set()
            for f in o.data.polygons:
                if f.material_index==i:ids.update(f.vertices)
            if ids:result.setdefault(slot.name.split('.')[0],[]).append(v[list(ids)])
    return {k:np.concatenate(a) for k,a in result.items()}
def stats(label,verts):
    if not len(verts):return
    data[label]={'min':verts.min(axis=0).round(5).tolist(),'max':verts.max(axis=0).round(5).tolist(),
        'low':verts[verts[:,2].argmin()].round(5).tolist(),'n':len(verts)}
worker=read('FieldPersonnel/Duty/SurveyDeskClerk')
for key,body in worker.items():
    xyz=np.column_stack((.39-body[:,1],2.58+body[:,0],.21+body[:,2]))
    stats(key,xyz)
    if key.endswith('Skin'):
        hands=xyz[(xyz[:,2]<1.44)&(xyz[:,2]>.74)]
        stats('handWest',hands[hands[:,0]<.94])
        stats('handEast',hands[hands[:,0]>.94])
for name,origin in [('Architecture/ExchangeOpticalBench',[5.6,3.22,.1]),('WorldKits/SpecimenCabinet',[0.,0.,0.]),
    ('FieldService/Outposts/ExchangeArcade',[0.,0.,0.])]:
    for k,v in read(name).items():stats(Path(name).name+'_'+k,v+origin)
rocks=np.array([[float(x) for x in s.split()[1:4]] for s in (root/'Content/SurveyData/MeridianVentifact.obj').read_text().splitlines() if s.startswith('v ')])
stats('specimen',rocks+[-.85,1.9,1.2])
for k,v in data.items():
    if k in ['Staff_Eye','Staff_Boot','Staff_Twill','Staff_Skin','handWest','handEast','specimen']:print(k,v)
(out/'ExchangeContacts.json').write_text(json.dumps(data,indent=1)+'\n')
