"""Author metre-scale modular extraction and intermodal equipment in Blender."""
from math import radians
from pathlib import Path
import bpy
import os
import runpy
from mathutils import Vector

architecture = runpy.run_path(str(Path(__file__).with_name("ModelFreightArchitecture.py")))

out = Path(__file__).resolve().parents[1] / "ArtSource" / "Freight"
out.mkdir(exist_ok=True)


def part(name, xyz, size, finish, rot=(0, 0, 0), pipe=False):
    if pipe:
        bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=.5, depth=1, location=xyz)
    else:
        bpy.ops.mesh.primitive_cube_add(size=1, location=xyz)
    item = bpy.context.object
    item.name = name
    item.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    item.rotation_euler = tuple(map(radians, rot))
    mat = bpy.data.materials.get(finish) or bpy.data.materials.new(finish)
    item.data.materials.append(mat)
    bevel = item.modifiers.new("Rolled edges", "BEVEL")
    bevel.width = min(.14, min(size)*.13)
    bevel.segments = 2
    bpy.ops.object.modifier_apply(modifier=bevel.name)
    return item


def beam(a, b, w, d, mat):
    v = Vector(b)-Vector(a)
    item = part("Member", (Vector(a)+Vector(b))/2, (w,d,v.length), mat)
    item.rotation_euler = v.to_track_quat('Z','Y').to_euler()


def derrick():
    for x in (-2,2):
        for y in (-2,2):
            part("Jack",(x,y,.5),(1.4,1.4,1),"Titanium")
            beam((x,y,1),(x*.43,y*.43,14),.35,.35,"Oxide")
    for i in range(4):
        z=1+i*3
        w=2-(z-1)*.085
        for side in (-1,1):
            beam((-w,w*side,z),(w-.25,(w-.25)*side,z+3),.17,.17,"Steel")
            beam((w*side,w,z),((w-.25)*side,-w+.25,z+3),.17,.17,"Steel")
    part("Top drive",(0,0,14),(3.1,3.1,1.3),"Oxide")
    part("Drill string",(0,0,6.8),(.55,.55,13.5),"Titanium",pipe=True)


def conveyor():
    for x in (-6,-1,5):
        h=2+(x+6)*.24
        for y in (-1,1):
            part("Bent",(x,y,h/2),(.35,.35,h),"Steel")
    for y in (-1.18,1.18):
        beam((-7,y,1.9),(7,y,5.5),.3,.32,"Oxide")
    beam((-7,0,1.78),(7,0,5.38),2.14,.46,"Graphite")
    for i in range(15):
        part("Idler",(-6.8+i*.96,0,2.02+i*.247),(.13,2.22,.13),"Titanium")


def gantry():
    for x in (-13,13):
        for y in (-4,4):
            part("Bogie",(x,y,1.1),(3.4,4.2,2.2),"Graphite")
            beam((x,y,2.2),(x*.91,y*.7,17),1.15,1.15,"Oxide")
        beam((x,-4,2),(x,3,15),.55,.55,"Titanium")
    for y in (-3,3):
        for z in (16,19):
            part("Crane bridge",(0,y,z),(32,1,1),"Oxide")
        for i in range(8):
            beam((-16+i*4,y,16),(-12+i*4,y,19),.45,.45,"Titanium")
    part("Trolley",(4,0,17),(4.8,7.8,2.6),"Graphite")
    for x in (2.3,5.7):
        for y in (-1,1):
            part("Hoist",(x,y,12),(.12,.12,8),"Steel")
    part("Spreader",(4,0,8),(6.2,2.6,.65),"Oxide")
    part("Operator cab",(13,-4.2,15.3),(3,3.5,3),"SolarRibbon")


def silo():
    for x in (-2.3,2.3):
        for y in (-2.3,2.3):
            part("Leg",(x,y,2.4),(.65,.65,4.8),"Steel")
    part("Hopper",(0,0,4.3),(5.2,5.2,3.2),"Graphite",pipe=True)
    part("Bin",(0,0,10),(7.6,7.6,11),"Titanium",pipe=True)
    for z in (5.2,8.3,11.5,14.8,15.65):
        part("Hoop",(0,0,z),(7.8,7.8,.21),"Oxide",pipe=True)
    for j in range(22):
        part("Ladder rung",(3.83,0,1+j*.66),(.35,.88,.12),"Steel")


selected=set(filter(None,os.environ.get("MERIDIAN_FREIGHT_MESHES","").split(",")))
for label, build in (("Drill",derrick),
                     ("Belt",conveyor),("Gantry",gantry),("Silo",silo)):
    if selected and "SM_"+label not in selected:continue
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build()
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.join()
    asset = bpy.context.object
    asset.name = "SM_"+label
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    mesh = asset.data
    uv = mesh.uv_layers.active
    uv.name="FreightFinish"
    metric=mesh.uv_layers.new(name="SurfaceMetres")
    roles = {"Oxide":"Clay","Graphite":"Frame","Steel":"Shell","Titanium":"Pipe","SolarRibbon":"Glass"}
    for face in mesh.polygons:
        finish = roles[mesh.materials[face.material_index].name]
        normal = face.normal
        right = Vector((-normal.y,normal.x,0)).normalized() if abs(normal.z)<.995 else Vector((1,0,0))
        up = normal.cross(right).normalized()
        coordinates = [(mesh.vertices[i].co.dot(right),mesh.vertices[i].co.dot(up)) for i in face.vertices]
        for loop,pair,axes in zip(face.loop_indices,architecture["Kit"].tile(coordinates,finish),coordinates):
            uv.data[loop].uv = pair
            metric.data[loop].uv = (axes[0]/2.8,axes[1]/2.8)
        face.material_index = 0
    mesh.materials.clear()
    mesh.materials.append(bpy.data.materials.new("FreightFinish"))
    bpy.ops.export_scene.fbx(filepath=str(out/(asset.name+".fbx")), bake_anim=False,
                             axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE")

# Architecture has its own atlas and metre-scale mesh builder.
architecture["build_architecture"]()
