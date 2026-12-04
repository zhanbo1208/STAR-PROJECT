"""Blender authoring source for the Meridian L-44 communications array.

Run in Blender background mode with --python-exit-code 1 --python BuildArray.py.
Pass -- --render <png> for the three-quarter asset view. Profile coordinates follow
the drawing in mm; one drawing mm represents 0.75 game metres. The mesh origin is
at mid-height so its deployed orbital position is also its envelope centre.
"""
from pathlib import Path
from math import cos, sin, radians, pi
import sys

import bpy
import bmesh
from mathutils import Vector


NAME = "SM_MeridianCommsArray"
OUT = Path(__file__).resolve().parent
METRES = 0.75
PAINT = (.125, .182, .198)
PANEL = (.200, .265, .272)
EDGE = (.33, .39, .39)
GRAPHITE = (.028, .045, .055)
METAL = (.115, .143, .151)
BRASS = (.51, .255, .073)
IVORY = (.67, .67, .55)
CYAN = (.045, .70, .94)
BLUE = (.019, .27, .57)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'


def material(name, light=0, opacity=1):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    node = mat.node_tree.nodes.get("Principled BSDF")
    color = mat.node_tree.nodes.new("ShaderNodeVertexColor")
    color.layer_name = "Finish"
    mat.node_tree.links.new(color.outputs["Color"], node.inputs["Base Color"])
    node.inputs["Metallic"].default_value = .52 if not light else .05
    node.inputs["Roughness"].default_value = .35 if not light else .25
    if light:
        mat.node_tree.links.new(color.outputs["Color"], node.inputs["Emission Color"])
        node.inputs["Emission Strength"].default_value = light
        node.inputs["Alpha"].default_value = opacity
    return mat


materials = [material("ArrayHull"), material("ArrayField", 1.4, .16), material("ArrayLight", 3.6)]
vertices, faces, finishes, colliders = [], [], [], []


def metres(point):
    x, y, z = point
    return (x*METRES, y*METRES, (z-1240)*METRES)


def loft(rings, color, slot=0, collision=False):
    """Join matching outlines, including the two end caps."""
    start, n = len(vertices), len(rings[0])
    local = [metres(p) for ring in rings for p in ring]
    vertices.extend(local)
    sides = [tuple(reversed(range(n)))]
    for j in range(len(rings)-1):
        for i in range(n):
            a, b = j*n+i, j*n+(i+1)%n
            sides.append((a,b,b+n,a+n))
    sides.append(tuple(range(len(local)-n,len(local))))
    faces.extend(tuple(start+i for i in face) for face in sides)
    finishes.extend([(slot,color)]*len(sides))
    if collision:
        colliders.append((local,sides))


def octagon(half, cut, z):
    k = half-cut
    return [(x,y,z) for x,y in [(half,k),(k,half),(-k,half),(-half,k),
            (-half,-k),(-k,-half),(k,-half),(half,-k)]]


def skirt(levels,color,collision=False):
    loft([octagon(half,cut,z) for z,half,cut in levels],color,collision=collision)


def radial(theta, radius, side, z):
    c,s = cos(theta),sin(theta)
    return (radius*c-side*s, radius*s+side*c, z)


def cassette(theta, inside, outside, width, low, high, color, bevel=2, slot=0, side=0, collision=False):
    """Chamfered rectangular case in a barycentric radial/tangent frame."""
    w=width/2
    cut=min(bevel,w*.4,(outside-inside)*.4)
    xy=[(inside+cut,-w),(outside-cut,-w),(outside,-w+cut),(outside,w-cut),
        (outside-cut,w),(inside+cut,w),(inside,w-cut),(inside,-w+cut)]
    loft([[radial(theta,r,t+side,z) for r,t in xy] for z in (low,high)],color,slot,collision)


def drum(levels,segments,color,slot=0,collision=False):
    loft([[(r*cos(2*pi*i/segments),r*sin(2*pi*i/segments),z)
           for i in range(segments)] for z,r in levels],color,slot,collision)


def arc(theta,spread,profile,color,slot=0,steps=10):
    """Closed annular sector; profile is the radial section in the drawing."""
    loft([[radial(theta+radians(spread)*(i/steps-.5),r,0,z) for r,z in profile]
          for i in range(steps+1)],color,slot)


def panel_xz(contour,front,back,color,slot=0,collision=False):
    # A sloped face can follow the armour taper without leaving a vertical seam.
    def face_y(y,z):
        return y(z) if callable(y) else y
    loft([[(x,face_y(y,z),z) for x,z in contour] for y in (front,back)],color,slot,collision)


def fastener(theta,r,t,z,size,up=False):
    # Six flats, seated in a darker boss rather than a dot printed on the panel.
    axis = Vector((0,0,1) if up else (cos(theta),sin(theta),0))
    first = Vector((-sin(theta),cos(theta),0))
    second = axis.cross(first)
    origin = Vector(radial(theta,r,t,z))
    loft([[origin+axis*h+size*(cos(i*pi/3)*first+sin(i*pi/3)*second)
          for i in range(6)] for h in (0,size*.36)],EDGE)


# Segmented octagonal mounting shoe, shock boots and a raised service platform.
skirt([(0,667,360),(18,700,386),(55,725,408),(118,706,397)],GRAPHITE,True)
skirt([(49,716,403),(69,725,408),(150,697,392),(169,680,382)],PAINT,True)
skirt([(164,676,380),(186,678,378),(206,662,366)],METAL)
drum([(197,658),(225,658),(247,633)],48,GRAPHITE,collision=True)
drum([(248,628),(265,641),(311,634),(328,610)],64,PANEL,collision=True)
drum([(328,510),(347,531),(376,518),(390,503)],48,METAL,collision=True)
for i in range(12):
    t=i*pi/6
    arc(t,27.8,[(532,328),(606,328),(606,339),(532,339)],PAINT,steps=6)
    arc(t,21.5,[(548,339),(555,339),(555,341),(548,341)],BRASS,steps=6)
    for side in (-81,81): fastener(t,580,side,339,7,up=True)
for i in range(8):
    t=i*pi/4
    # Follow the tapered shoe face, including the diagonal clipped corners.
    def shoe_panel(width,low,high,side,offset,color):
        rings=[]
        for z in (low,high):
            f=(z-69)/81
            half,cut=725-28*f,408-16*f
            radius=half if i%2==0 else (2*half-cut)/2**.5
            rings.append([radial(t,radius+d,side+y,z) for d,y in
                          [(offset-3,-width/2),(offset,-width/2),(offset,width/2),(offset-3,width/2)]])
        loft(rings,color)
    shoe_panel(336,88,138,0,1.5,GRAPHITE)
    for j in range(-5,6):
        shoe_panel(15,93,133,j*27,4,METAL)
    for side in (-187,187):
        shoe_panel(22,85,140,side,3,BRASS)

# Three core stages, dark recessed radiator stack, and the foot of the pylon.
drum([(384,419),(410,440),(446,414),(459,374)],32,GRAPHITE,collision=True)
drum([(447,369),(468,380),(495,355)],24,BRASS)
skirt([(453,253,94),(520,252,98),(1340,174,70),(2004,123,54)],GRAPHITE,True)
for lo,hi,rad in [(490,905,219),(929,1348,187),(1372,1950,143)]:
    drum([(lo,rad),(lo+16,rad+9),(hi-17,rad-12),(hi,rad-24)],20,METAL)
    for z in range(lo+31,hi-12,37):
        drum([(z,rad+3),(z+4,rad+8),(z+11,rad+8),(z+16,rad)],28,GRAPHITE)

# Three distinct front armour blades. Their deep side returns enclose the spines.
def front(z): return -279+.085*(z-460)
def front_at(offset): return lambda z:front(z)+offset
central=[(-102,466),(102,466),(151,1850),(138,2050),(-138,2050),(-151,1850)]
panel_xz(central,front_at(-1),front_at(52),PAINT,collision=True)
panel_xz([(-87,510),(87,510),(125,1850),(112,2000),(-112,2000),(-125,1850)],
         front_at(-7),front_at(1),PANEL)
for sign in (-1,1):
    shape=[(122,465),(363,548),(299,1642),(180,1947),(152,1852)]
    panel_xz([(sign*x,z) for x,z in shape],front_at(7),front_at(149),PAINT,collision=True)
    panel_xz([(sign*x,z) for x,z in [(142,504),(337,571),(285,1622),(195,1846)]],
             front_at(3),front_at(9),PANEL)
    panel_xz([(sign*x,z) for x,z in [(139,506),(144,508),(174,1430),(168,1430)]],
             front_at(-2),front_at(4),BRASS)
    plate=[(201,628),(311,657),(305,942),(293,957),(200,952),(192,941)]
    panel_xz([(sign*x,z) for x,z in plate],front_at(-13),front_at(6),GRAPHITE)
    for z in range(685,933,35):
        panel_xz([(sign*x,h) for x,h in [(204,z),(294,z+4),(289,z+13),(205,z+10)]],
                 front_at(-17),front_at(-12),EDGE)
    for z in (675,1270,1800):
        panel_xz([(sign*x,h) for x,h in [(6,z),(78,z),(78,z+3),(6,z+3)]],
                 front_at(-9),front_at(-7),METAL)
    # Rear load rails and clipped service lines run from the foot to the crown.
    angle=radians(60 if sign>0 else 120)
    cassette(angle,155,224,80,470,2010,PAINT,8)
    for side in (-23,0,23):
        cassette(angle,223,232,10,515,1960,BRASS if side==0 else EDGE,3,side=side)
    for z in range(573,1950,115):
        cassette(angle,230,239,75,z,z+9,GRAPHITE,3)

# Stencil strokes cut into the two-digit equipment tag on the centre blade.
panel_xz([(-62,985),(59,985),(69,995),(69,1090),(-62,1090)],
         front_at(-10),front_at(-6),GRAPHITE)
for x,z,w,h in [(-44,1003,9,68),(-44,1065,37,9),(-44,1001,37,9),
                (-14,1003,8,68),(26,1003,9,68),(14,1057,14,8),(15,1001,32,8)]:
    panel_xz([(x,z),(x+w,z),(x+w,z+h),(x,z+h)],front_at(-12),front_at(-10),IVORY)
for z in (582,590,598):
    panel_xz([(-63,z),(65,z),(65,z+3),(-63,z+3)],front_at(-9),front_at(-7),BRASS)

# Recessed service hatch and protected cable races on the right face.
cassette(0,165,290,247,738,1215,PAINT,13,collision=True)
cassette(0,286,296,212,773,1180,BRASS,9)
cassette(0,295,302,195,782,1171,GRAPHITE,8)
cassette(0,301,307,170,805,1149,PANEL,9)
for z in range(826,954,25):
    cassette(0,307,314,122,z,z+8,METAL,2)
for z in (801,1153):
    for side in (-91,91): fastener(0,303,side,z,4)

# Twelve recessed projectors. Their complete housings stay inside r=375.
drum([(1401,217),(1420,264),(1589,264),(1610,217)],24,GRAPHITE,collision=True)
for i in range(12):
    t=i*pi/6
    cassette(t,234,325,127,1395,1622,GRAPHITE,10)
    cassette(t,300,361,104,1425,1593,PANEL,8,collision=True)
    cassette(t,359,369,88,1447,1564,GRAPHITE,5)
    for k in range(5):
        z=1464+k*18
        cassette(t,368,371,68,z,z+6,CYAN if k==2 else METAL,2,slot=2 if k==2 else 0)
    for side in (-53,53):
        cassette(t,297,353,8,1435,1586,BRASS,2,side=side)

# Nested U-shaped receiver. Both forks have open throats and an inner brass reveal.
def fork(width,inner,z0,z1,bottom,cap):
    w=width/2; k=inner/2
    return [(-w+15,z0),(w-15,z0),(w,z0+15),(w,z1-cap),(w+25,z1-48),
            (k+13,z1),(k,bottom+12),(k-12,bottom),(-k+12,bottom),
            (-k,bottom+12),(-k-13,z1),(-w-25,z1-48),(-w,z1-cap),(-w,z0+15)]
panel_xz(fork(405,253,1940,2443,2041,125),28,156,METAL)
panel_xz(fork(412,252,1957,2480,2057,148),-147,-57,PAINT)
panel_xz(fork(300,254,2017,2406,2053,84),-150,-145,BRASS)
panel_xz(fork(268,166,2058,2380,2124,79),-44,33,PANEL)
for sign in (-1,1):
    # Two convex cheek colliders leave the receiver opening accessible.
    panel_xz([(sign*x,z) for x,z in [(140,2010),(202,2010),(212,2420),(140,2458)]],
             -133,132,GRAPHITE,collision=True)
    panel_xz([(sign*x,z) for x,z in [(142,2318),(199,2310),(224,2430),(155,2464)]],
             -153,-146,EDGE)
panel_xz([(-53,2125),(53,2125),(62,2151),(62,2279),(45,2304),(-45,2304),(-62,2279),(-62,2151)],
         -49,48,GRAPHITE)
for z in range(2144,2281,21):
    panel_xz([(-42,z),(42,z),(42,z+4),(-42,z+4)],-52,-48,BLUE,2)

# One levitating field: 12 volumes, 30-degree pitch, 4.4-degree separation.
# No collision primitive or supporting geometry extends into the field.
for i in range(12):
    t=i*pi/6
    profile=[(540,1468),(550,1447.5),(731,1447.5),(750,1468),
             (750,1552),(731,1572.5),(550,1572.5),(540,1552)]
    arc(t,25.6,profile,BLUE,1,steps=16)
    for radius,z,thickness in [(748,1551,3),(748,1468,2),(541,1551,2),(727,1572,1.5)]:
        arc(t,25.6,[(radius-2,z),(radius,z),(radius,z+thickness),(radius-2,z+thickness)],CYAN,2,16)
    for band in range(4):
        r=579+band*29
        arc(t+radians((band-1.5)*1.1),19-band,[(r,1571),(r+1.3,1571),(r+1.3,1573),(r,1573)],BLUE,2,12)
    for end in (-12.6,12.6):
        arc(t+radians(end),.22,[(550,1571),(731,1571),(731,1574),(550,1574)],CYAN,2,2)


def mesh_object(name,points,polygons):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],polygons)
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    return obj


hull=mesh_object(NAME,vertices,faces)
mesh=hull.data
for mat in materials: mesh.materials.append(mat)
paint=mesh.color_attributes.new(name="Finish",type='BYTE_COLOR',domain='CORNER')
uv=mesh.uv_layers.new(name="PlateMetres")
for face,(slot,color) in zip(mesh.polygons,finishes):
    face.material_index=slot
    normal=face.normal
    dominant=max(range(3),key=lambda i:abs(normal[i]))
    axes=((1,2),(0,2),(0,1))[dominant]
    for index in face.loop_indices:
        vertex=mesh.vertices[mesh.loops[index].vertex_index].co
        uv.data[index].uv=(vertex[axes[0]]/32,vertex[axes[1]]/32)
        paint.data[index].color=(*color,1)
bm=bmesh.new()
bm.from_mesh(mesh)
bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
bm.to_mesh(mesh)
bm.free()
for i,(points,polygons) in enumerate(colliders):
    obj=mesh_object(f"UCX_{NAME}_{i:02}",points,polygons)
    obj.hide_render=True

bpy.context.view_layer.update()
assert all(abs(v-expect)<.02 for v,expect in zip(hull.dimensions,(1125,1125,1860))),list(hull.dimensions)
bpy.ops.export_scene.fbx(filepath=str(OUT/(NAME+".fbx")),axis_forward='-Y',axis_up='Z',
                         bake_anim=False,use_triangles=True,mesh_smooth_type='FACE',
                         colors_type='LINEAR',use_tspace=False)
print(f"{NAME}: {list(hull.dimensions)} m, {len(faces)} faces, {len(colliders)} collision shells")

if "--render" in sys.argv:
    render_path=Path(sys.argv[sys.argv.index("--render")+1])
    scene.render.engine='CYCLES'
    scene.cycles.samples=24
    scene.cycles.use_denoising=True
    scene.world=bpy.data.worlds.new("Orbit")
    scene.world.use_nodes=True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value=(.12,.17,.22,1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value=.43
    def aim(obj,point):
        obj.rotation_euler=(Vector(point)-obj.location).to_track_quat('-Z','Y').to_euler()
    for pos,power,size,color in [((-2500,-3200,3500),5e8,2000,(1,.86,.67)),
                                 ((2400,-1500,1300),2e8,1800,(.62,.84,1)),
                                 ((2000,2000,1600),6e8,1000,(.73,.89,1))]:
        bpy.ops.object.light_add(type='AREA',location=pos)
        lamp=bpy.context.object;lamp.data.energy=power;lamp.data.shape='DISK'
        lamp.data.size=size;lamp.data.color=color;aim(lamp,(0,0,0))
    bpy.ops.object.camera_add(location=(2130,-4090,1570))
    camera=bpy.context.object;aim(camera,(0,0,-25))
    camera.data.type='ORTHO';camera.data.ortho_scale=2530;camera.data.clip_end=25000
    scene.camera=camera
    scene.render.resolution_x=1160;scene.render.resolution_y=1024;scene.render.resolution_percentage=100
    scene.render.filepath=str(render_path)
    bpy.ops.render.render(write_still=True)
