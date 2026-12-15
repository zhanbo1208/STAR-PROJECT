"""Skinned, single-section shadow LOD for the production pressure suit.
Reuses every joint and vertex group. The two clear visors transmit the key.
"""
from pathlib import Path
import json,bpy,bmesh,sys,hashlib,numpy as np
from mathutils import Vector
here=Path(__file__).resolve().parent
root=here.parents[1]
source=here.parent/'Crew'
dst=here/'Casts/SurveyorShade.fbx'
evidence=root/'Build/Fieldwork/Evidence/After'
meta=json.loads((source/'Skeleton.json').read_text())
materials=json.loads((source/'Materials.json').read_text())['slots']
def digest(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(source/'Surveyor.blend'))
bpy.context.preferences.filepaths.save_version=0
ob=bpy.data.objects['Surveyor']
rig=ob.find_armature()
assert [b.name for b in rig.data.bones] and {b.name for b in rig.data.bones}=={b['name'] for b in meta['bones']}
assert len(ob.data.materials)==len(materials)==24
print('Rig',len(rig.data.bones),len(ob.data.vertices),[s.name for s in ob.data.materials])
names=[s.name for s in ob.data.materials]
def points():
    return np.array([tuple(ob.matrix_world@v.co) for v in ob.data.vertices])
rig.data.pose_position='REST'
bpy.context.view_layer.update()
a=points()
selection={}
def bounds(A):return np.stack([A.min(axis=0),A.max(axis=0)])
assert np.max(np.abs(bounds(a)-np.array([meta['bounds'][k+'_blender_m'] for k in ('min','max')])))<.0001
info=dict(skinned=digest(source/'Surveyor.fbx'),blend=digest(source/'Surveyor.blend'),joints=len(rig.data.bones),
    slots={},extents=bounds(a).tolist())
for i,slot in enumerate(names):
    ids=set()
    for f in ob.data.polygons:
        if f.material_index==i:ids.update(f.vertices)
    if ids and 'Visor_' not in slot:selection[slot]=list(ids)[::23]
    if ids:info['slots'][slot]=bounds(a[list(ids)]).round(5).tolist()
clear=[i for i,n in enumerate(names) if 'Visor_' in n]
assert len(clear)==2
m=ob.data
bm=bmesh.new()
bm.from_mesh(m)
faces=[f for f in bm.faces if f.material_index in clear]
bmesh.ops.delete(bm,geom=faces,context='FACES')
for f in bm.faces:
    f.material_index=0
    f.smooth=True
for edge in bm.edges:edge.smooth=True
bm.to_mesh(m);bm.free()
m.materials.clear()
m.materials.append(bpy.data.materials.new('ShellDepth'))
for layer in list(m.uv_layers):m.uv_layers.remove(layer)
for att in list(m.color_attributes):m.color_attributes.remove(att)
m.calc_loop_triangles()
info['before']=len(m.loop_triangles)
for o in bpy.context.view_layer.objects:o.select_set(False)
ob.select_set(True)
bpy.context.view_layer.objects.active=ob
# Bound the edge-collapse error through surface sampling after reduction.
# Keep contact soles, fingers and the facial silhouette at higher density.
g=ob.vertex_groups.new(name='ShadowContour')
protect=[v.index for v in m.vertices if v.co.z<.085 or (v.co.z>1.5 and v.co.x>.03) or abs(v.co.y)>.306]
g.add(protect,.30,'REPLACE')
mod=ob.modifiers.new('Contact shadow','DECIMATE')
mod.decimate_type='COLLAPSE'
mod.ratio=.17
mod.use_collapse_triangulate=True
mod.vertex_group=g.name
mod.invert_vertex_group=True
mod.vertex_group_factor=.002
bpy.ops.object.modifier_move_to_index(modifier=mod.name,index=0)
assert 'FINISHED' in bpy.ops.object.modifier_apply(modifier=mod.name)
ob.vertex_groups.remove(ob.vertex_groups['ShadowContour'])
m=ob.data
# Keep the actual tread support plane. Weld sub-micron remnants around the
# seam ends before triangulating to match the FBX import tolerance.
bm=bmesh.new();bm.from_mesh(m)
for v in bm.verts:
    if v.co.z<.00085:v.co.z=0.
bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.000005)
bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=.000003)
bmesh.ops.triangulate(bm,faces=list(bm.faces))
slivers=[f for f in bm.faces if f.calc_area()<1.e-10]
if slivers:bmesh.ops.delete(bm,geom=slivers,context='FACES')
bm.to_mesh(m);bm.free()
m.validate(verbose=False);m.update()
m.calc_loop_triangles()
print('Shadow triangles',len(m.loop_triangles))
info['triangles']=len(m.loop_triangles)
assert info['triangles']<info['before']*.52
assert all(any(g.weight>.001 for g in v.groups) for v in m.vertices)
B=points()
info['reduced']=bounds(B).tolist()
assert np.max(np.abs(bounds(a)-bounds(B)))<.012
from mathutils.bvhtree import BVHTree
tree=BVHTree.FromPolygons(B.tolist(),[tuple(t.vertices) for t in m.loop_triangles],all_triangles=True)
errs=[]
for key,ids in selection.items():
    ds=[tree.find_nearest(v)[3] for v in a[ids]]
    errs.extend(ds)
    if max(ds)>.006:print(key,len(ds),np.round(np.percentile(ds,[50,95,99,100])*1000,3))
print('After reduction',bounds(B),'Modifiers',[(md.name,md.type) for md in ob.modifiers])
info['sample_mm']=dict(count=len(errs),p50_p95_p99_max=np.percentile(1000.*np.array(errs),[50,95,99,100]).round(4).tolist())
print(info['sample_mm'])
assert info['sample_mm']['p50_p95_p99_max'][2]<9.
# One UV layer for UE's import path. It is never sampled by the depth pass.
uv=m.uv_layers.new(name='Local')
for poly in m.polygons:
    i=max(range(3),key=lambda n:abs(poly.normal[n]))
    for k in poly.loop_indices:
        x,y,z=m.vertices[m.loops[k].vertex_index].co
        uv.uv[k].vector=((y,z),(x,z),(x,y))[i]
rig.select_set(True)
bpy.context.view_layer.objects.active=rig
opts=meta['fbx_export']
opts['object_types']=set(opts['object_types'])
bpy.ops.export_scene.fbx(filepath=str(dst),**opts)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.fbx_import(filepath=str(dst))
o,=[o for o in bpy.context.scene.objects if o.type=='MESH']
assert len(o.data.materials)==1 and o.find_armature()
assert {b.name for b in o.find_armature().data.bones}=={b['name'] for b in meta['bones']}
o.data.calc_loop_triangles()
print('Readback',len(o.data.loop_triangles),info['triangles'])
assert len(o.data.loop_triangles)==info['triangles']
info['sha256']=digest(dst)
(evidence/'SuitShade.json').write_text(json.dumps(info,indent=1)+'\n')
print('Skin verified',len(o.data.loop_triangles),len(o.find_armature().data.bones))
