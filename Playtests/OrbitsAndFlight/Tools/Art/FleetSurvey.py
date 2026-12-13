"""Measure artists' assemblies, flattened FBX and shipping pivots with no in-scene scaling."""
import sys,json,csv,hashlib,math
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[2]
art=root/'ArtSource/Fleet'
evidence=root/'Build/Fieldwork/Evidence'
def flat(seq,attr,width,dtype):
    a=np.empty(len(seq)*width,dtype)
    seq.foreach_get(attr,a)
    return a.reshape((-1,width))
def triangles(obj,world,pivot=None):
    data=obj.data
    local=flat(data.vertices,'co',3,np.float32)
    m=np.array(world,dtype=float)
    v=local@m[:3,:3].T+m[:3,3]
    if pivot is not None:v+=np.asarray(pivot)
    data.calc_loop_triangles()
    f=flat(data.loop_triangles,'vertices',3,np.int32)
    ids=flat(data.loop_triangles,'material_index',1,np.int32).ravel()
    names=np.array([s.name.split('.')[0] for s in data.materials])
    return v,f,names[ids]
def union(parts):
    pts=[];face=[];names=[];offset=0
    for v,f,t in parts:
        pts.append(v);face.append(f+offset);names.append(t)
        offset+=len(v)
    return np.vstack(pts),np.vstack(face),np.concatenate(names)
def read_model(name,meta):
    bpy.ops.wm.open_mainfile(filepath=str(art/name/(name+'.blend')))
    state={}
    deps=bpy.context.evaluated_depsgraph_get()
    for key,record in meta.items():
        group=bpy.data.collections[key]
        result=[]
        for obj in group.objects:
            if obj.type!='MESH':continue
            evaluated=obj.evaluated_get(deps)
            result.append(triangles(evaluated,evaluated.matrix_world))
        state[key]=union(result)
    return state
def fbx(name,item):
    src=art/name/(item['mesh']+'.fbx')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.fbx_import(filepath=str(src))
    return union(triangles(o,o.matrix_world,item['pivot_m']) for o in bpy.context.scene.objects if o.type=='MESH')
def subset(obj,material):
    v,f,s=obj
    a=f[s==material]
    if not len(a):return np.empty((0,3))
    return v[np.unique(a.ravel())]
def bvh(vertices,faces):
    return BVHTree.FromPolygons(vertices.tolist(),faces.tolist(),all_triangles=True,epsilon=.00001)
def source_record(item,obj,saved,installed,source):
    v,f,t=obj
    a,b,c=saved
    delta=1000.*np.max(np.abs(np.r_[a.min(0)-v.min(0),a.max(0)-v.max(0)]))
    radii=np.ptp(v,axis=0)
    materials={str(m):int(np.sum(t==m)) for m in np.unique(t)}
    stock=np.array([float(installed[k+'_m']) for k in 'xyz'])
    return dict(package=installed['package'],sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
       pivot_m=item['pivot_m'],faces=len(f),source_faces=len(b),slots=materials,box_mm=(np.r_[v.min(0),v.max(0)]*1000).round(3).tolist(),
       size_m=radii.round(5).tolist(),box_disagreement_mm=round(float(delta),4),
       triangle_difference=len(f)-int(installed['triangles'].split('|')[0]),
       size_change_mm=((radii-stock)*1000).round(3).tolist(),
       imported_slots_differ=set(materials)!=set(x.split('=')[0] for x in installed['slots'].split('|')))
def heights(obj,xs,ys):
    v,f,_=obj
    cast=bvh(v,f)
    rows=[]
    for x in xs:
        for y in ys:
            a=cast.ray_cast((x,y,6.),(0,0,-1))[0]
            b=cast.ray_cast((x,y,-6.),(0,0,1))[0]
            if a and b:rows.append([x,y,round(b.z,5),round(a.z,5)])
    return rows
def check(variant):
    path=evidence/variant/'FleetSources.json'
    if variant=='Recovery':assert not path.exists()
    shipping={k['package'].split('/')[-1]:k for k in csv.DictReader((evidence/'Before/meshes.csv').open(encoding='utf-8-sig'))}
    report={}
    for name in ('Tern','Wisp','Bale'):
        folder=art/name
        meta=json.loads((folder/(name+'_Parts.json')).read_text())
        saved=read_model(name,meta)
        pieces={}
        rec=dict(parts={})
        for key,item in meta.items():
            obj=pieces[key]=fbx(name,item)
            src=folder/(item['mesh']+'.fbx')
            r=source_record(item,obj,saved[key],shipping[item['mesh']],src)
            rec['parts'][key]=r
            print(name,key,'LOD0',r['faces'],'editable',r['source_faces'],'box',r['box_disagreement_mm'],'old package delta',r['triangle_difference'],flush=True)
        if name=='Tern':
            record={}
            for key in ('GearNose','GearPort','GearStarboard'):
                wheel=subset(pieces[key],'Tyre')
                z=wheel[:,2].min()
                contact=wheel[wheel[:,2]<z+.001]
                record[key]=dict(z_m=round(float(z),6),contact_plane_span_mm=(np.ptp(contact,axis=0)*1000).round(3).tolist(),
                             contact_band_mm=(np.r_[contact.min(0),contact.max(0)]*1000).round(3).tolist())
            rec['tyres']=record
            rec['coplanar_delta_mm']=round(float(np.ptp([p['z_m'] for p in record.values()]))*1000,3)
            print('Three-point height',rec['coplanar_delta_mm'],flush=True)
        v,f,_=pieces['Hull']
        rec['profile_x_y_bottom_top_m']=heights(pieces['Hull'],
            np.arange(-5,6,.5).tolist() if name!='Bale' else np.arange(-9,9.5,.5).tolist(),
            [0.,.45,.8,1.05,1.33,1.60,1.85,2.11,2.27,2.46,2.78,3.17,3.45,3.72])
        rec['keel_m']=round(float(v[:,2].min()),6)
        report[name]=rec
    path.write_text(json.dumps(report,indent=1)+'\n',encoding='utf-8')
if __name__=='__main__':check(sys.argv[-1])
