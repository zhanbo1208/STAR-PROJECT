"""Blender fabrication primitives, metre UVs and FBX export for the Meridian kit."""
from math import cos, sin, pi
from pathlib import Path
import bmesh
import bpy
from mathutils import Vector

OUT = Path(__file__).resolve().parents[1] / "ArtSource" / "MeridianTransit"
OUT.mkdir(exist_ok=True, parents=True)
verts, faces, finishes = [], [], []
PEARL, DARK, STEEL = "Porcelain", "Graphite", "Titanium"
SEAT, POLE, WINDOW = "Upholstery", "SafetyGrip", "Clear"
BLUE, WHITE, WARM, TRIM = "Azure", "Diffuser", "Courtesy", "LineLight"


def solid(rings, mat):
    start, n = len(verts), len(rings[0])
    for ring in rings:
        verts.extend(ring)
    polygons = [tuple(range(start+n-1, start-1, -1))]
    for j in range(len(rings)-1):
        a = start+j*n
        polygons.extend((a+i, a+(i+1)%n, a+n+(i+1)%n, a+n+i) for i in range(n))
    polygons.append(tuple(range(len(verts)-n, len(verts))))
    faces.extend(polygons)
    finishes.extend([mat]*len(polygons))


def section(x1, x2, yz, mat):
    solid([[(x,y,z) for y,z in yz] for x in (x1,x2)],mat)


def rounded(w, h, r):
    r = min(r,w*.48,h*.48)
    return [(sx*(w/2-r)+r*cos((i+j/3)*pi/2),sy*(h/2-r)+r*sin((i+j/3)*pi/2))
            for i,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))) for j in range(4)]


def plate(x,y,z,w,d,h,mat,r=.04):
    rim = rounded(w,d,r)
    solid([[(x+u,y+v,k) for u,v in rim] for k in (z-h/2,z+h/2)],mat)


def bar(a,b,r,mat,n=8):
    a,b=Vector(a),Vector(b)
    axis=(b-a).normalized()
    side=axis.cross(Vector((1,0,0)) if abs(axis.z)>.94 else Vector((0,0,1))).normalized()
    up=side.cross(axis)
    solid([[tuple(p+r*(side*cos(2*pi*k/n)+up*sin(2*pi*k/n))) for k in range(n)] for p in (a,b)],mat)


def export(name, hulls=()):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mesh=bpy.data.meshes.new(name)
    # FBX import into UE reflects the Blender Y axis.
    mesh.from_pydata([(x,-y,z) for x,y,z in verts],[],faces)
    mats=list(dict.fromkeys(finishes))
    for m in mats:
        mesh.materials.append(bpy.data.materials.new(m))
    for p,m in zip(mesh.polygons,finishes):
        p.material_index=mats.index(m)
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    uv=mesh.uv_layers.new(name="Metres")
    for p in mesh.polygons:
        axis=max(range(3),key=lambda k:abs(p.normal[k]))
        for i in p.loop_indices:
            v=mesh.vertices[mesh.loops[i].vertex_index].co
            uv.data[i].uv=(v[(axis+1)%3],v[(axis+2)%3])
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    for i,(lo,hi) in enumerate(hulls):
        hull=bpy.data.meshes.new("Convex")
        points=[(x,-y,z) for z in (lo[2],hi[2]) for x,y in
                ((lo[0],lo[1]),(hi[0],lo[1]),(hi[0],hi[1]),(lo[0],hi[1]))]
        hull.from_pydata(points,[],[(0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)])
        collider=bpy.data.objects.new(f"UCX_{name}_{i:02}",hull)
        bpy.context.collection.objects.link(collider)
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+".fbx")),bake_anim=False,
                             axis_forward="-Y",axis_up="Z",mesh_smooth_type="FACE")
    verts.clear()
    faces.clear()
    finishes.clear()
