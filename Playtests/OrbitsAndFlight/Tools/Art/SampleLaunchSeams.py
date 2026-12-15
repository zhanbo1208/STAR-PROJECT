"""Measure tangents and bake directional clearance in the registered paint UVs.
Run on the actual CrewCabin.blend. Internal bakes go to FIELDWORK_SCRATCH.
"""
import os, sys, math, json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
import bpy
sys.dont_write_bytecode=True
src=Path(bpy.data.filepath).parent
sys.path.insert(0,str(src.parent/'SurveyCraft'))
import LaunchModel as model

out=Path(os.environ['FIELDWORK_EVIDENCE'])/'After'
scratch=Path(os.environ['FIELDWORK_SCRATCH'])
assembly=bpy.data.objects['CrewFuselage']
m=assembly.data
m.calc_loop_triangles()
m.calc_tangents(uvmap='UVDetail')
wing=m.materials.find(model.WING_SKIN)
hull=m.materials.find(model.SKIN)
assert min(wing,hull)>=0

def field(arr,what,width,dtype='f'):
    raw=np.empty(len(arr)*width,dtype)
    arr.foreach_get(what,raw)
    return raw.reshape(-1,width)
vertices=field(m.vertices,'co',3)
triangle=field(m.loop_triangles,'vertices',3,'i')
slot=field(m.loop_triangles,'material_index',1,'i').ravel()
loops=field(m.loop_triangles,'loops',3,'i')
uv=field(m.uv_layers['UVDetail'].uv,'vector',2)
n=field(m.loops,'normal',3)
t=field(m.loops,'tangent',3)
b=field(m.loops,'bitangent',3)
alpha=field(m.color_attributes['SurfaceFinish'].data,'color',4)[:,3]
colour=alpha[loops[slot==wing]]
assert np.max(np.ptp(colour,axis=1))<.01
x=vertices[triangle].astype('d')
area=np.linalg.norm(np.cross(x[:,1]-x[:,0],x[:,2]-x[:,0]),axis=1)*.5
a,c=uv[loops[:,1]]-uv[loops[:,0]],uv[loops[:,2]]-uv[loops[:,0]]
det=a[:,0]*c[:,1]-a[:,1]*c[:,0]
metrics={}
for i,mat in enumerate(m.materials):
    mask=slot==i
    it=loops[mask].ravel()
    stats={'triangles':int(mask.sum()),'uv_area_below_1e-10':int((abs(det[mask])<2e-10).sum()),
           'sub_mm2':int((area[mask]<1.e-6).sum()),'area_m2':float(area[mask].sum())}
    for label,data in [('normal',n),('tangent',t),('bitangent',b)]:
        d=np.linalg.norm(data[it],axis=1)
        stats[label+'_bad']=int((~np.isfinite(d)|(d<1.e-4)).sum())
    bad=np.flatnonzero(mask&((((np.linalg.norm(t,axis=1)<1.e-4)|(np.linalg.norm(b,axis=1)<1.e-4))[loops]).any(axis=1)))
    if len(bad):
        stats['trouble']=[dict(triangle=int(i),mm2=round(float(area[i]*1e6),7),verts=triangle[i].tolist(),
            coords=x[i].round(7).tolist(),uv=uv[loops[i]].tolist(),N=n[loops[i]].tolist(),T=t[loops[i]].tolist())
            for i in bad]
    stats['orthogonality_p999']=float(np.percentile(abs(np.sum(n[it]*t[it],axis=1)),99.9))
    if any(v>0 for k,v in stats.items() if k.endswith('_bad')):print(mat.name,len(bad),"affected triangles",flush=True)
    metrics[mat.name]=stats
n_faces=len(triangle)
print('Triangles',n_faces,'UV determinant exceptions',int((abs(det)<2.e-10).sum()),'codes',np.unique(colour),flush=True)
(out/'LaunchTangents.json').write_text(json.dumps(dict(alpha_codes=np.unique(colour).tolist(),metrics=metrics),indent=2)+'\n')
if '--tangents' in sys.argv:
    print('Tangent audit complete')
else:
    tree=BVHTree.FromObject(assembly,bpy.context.evaluated_depsgraph_get())
    def target(i):
        return BVHTree.FromPolygons(vertices.tolist(),triangle[slot==i].tolist(),all_triangles=True)
    # Cosine-weighted Fibonacci points. Distance attenuation prevents a fin
    # half a metre away from permanently shadowing the tail.
    rays=[]
    for j in range(20):
        s=(j+.5)/20.
        angle=j*2.39996322973
        rays.append((math.sqrt(s)*math.cos(angle),math.sqrt(s)*math.sin(angle),math.sqrt(1.-s)))
    def visibility(pos,normal):
        start=pos+.0024*normal
        u=normal.orthogonal().normalized()
        v=normal.cross(u)
        ao=0.
        for dx,dy,dz in rays:
            d=tree.ray_cast(start,dx*u+dy*v+dz*normal,.42)[3]
            if d is not None:ao+=(1.-d/.42)**2
        return 1.-ao/len(rays)
    data={}
    for i,width,height in [(wing,1080,256),(hull,1072,336)]:
        skin=target(i)
        result=np.full((height,width),-1.,dtype='f')
        slopes=np.full((2,height,width),np.nan,dtype='f')
        for col in range(width):
            u=(col+.5)/width
            if i==wing:
                y=1.38+10.54*u
                leading,trailing,*_=model.section(y)
                isolated=y>3.26 and min(abs(y-a) for a in (4.774,7.21))>.28
                direction=Vector((0.,0.,-1.))
            else:
                x0=-7.41+15.6393*u
                direction=Vector((0.,-1.,0.))
                isolated=False
            for row in range(height):
                v=1.-(row+.5)/height
                ray=(leading+(trailing-leading)*v,y,4.) if i==wing else (x0,3.2,-1.18+4.78*v)
                p,normal,k,d=skin.ray_cast(ray,direction)
                if p is None or normal.dot(direction)>-.03:continue
                if i==wing:
                    slopes[:,row,col]=(-normal.x/normal.z,-normal.y/normal.z)
                else:
                    slopes[:,row,col]=(-normal.x/normal.y,-normal.z/normal.y)
                if normal.dot(direction)<-.18:result[row,col]=1. if isolated else visibility(p,normal)
        key='Wing' if i==wing else 'Hull'
        data[key]=result
        data[key+'Slope']=slopes
        print(key,'valid',np.count_nonzero(result>=0),'AO',np.percentile(result[result>=0],[1,10,50,90]),flush=True)
    np.savez_compressed(scratch/'ClearanceBake.npz',**data)
