"""Shared metric fabrication for fieldwork additions. Frame is Blender +X forward, -Y starboard."""
from pathlib import Path
from math import cos,sin,pi,tau
import sys, hashlib, json, runpy, os
sys.dont_write_bytecode=True
import bpy,bmesh
from mathutils import Matrix, Vector
BASE=Path(__file__).resolve().parent
ROOT=BASE.parents[1]
sys.path.insert(0,str(ROOT/'ArtSource/FieldService'))
import Fabrication as shop

# Slot colours are linear Blender inspection colours. Engine slots point to finished materials.
palettes={
    'SettlementArt/Finishes':dict(ServiceIvory=(.78,.735,.616),CastAggregate=(.36,.322,.26),MillSteel=(.068,.094,.109),
        GalleryTeal=(.045,.126,.147),OxidePrimer=(.42,.083,.026),BrushedNickel=(.427,.474,.48),
        CraneOchre=(.83,.39,.033),CeramicLagging=(.535,.53,.487),EnclosurePane=(.072,.148,.16),
        OpalStrip=(.95,.83,.6),ApronGrit=(.173,.173,.144),Refractory=(.412,.275,.19)),
    'Transit/Finishes':dict(TractionIron=(.06,.068,.076),EnamelCream=(.675,.588,.487),DoorBrass=(.58,.336,.092),
        AxlePolish=(.5,.523,.515),TransitTeal=(.051,.104,.087),WindowGasket=(.015,.022,.025),LampOpal=(.89,.793,.56),
        SaddleWeave=(.153,.224,.195),TransitGlazing=(.043,.088,.078),CabinLinoleum=(.12,.124,.108)),
    'CrewCabin/Finishes':dict(M_Hull_Paint=(.73,.68,.59),M_Hull_Trim=(.14,.128,.119),M_Hull_Accent=(.59,.052,.034),
        M_Safety_Yellow=(.849,.425,.069),M_Airlock_Insulation=(.414,.427,.418),M_Metal_Bare=(.286,.32,.327),
        M_Metal_Polished=(.615,.635,.634),M_Shoe_Rubber=(.016,.021,.025),M_Cabin_DeckTread=(.079,.086,.09),
        M_FieldBag_Canvas=(.256,.241,.164),M_Console_Matte=(.032,.05,.06),M_Seat_Fabric=(.234,.282,.237),
        M_Engine_Heat=(.33,.28,.237),M_Nozzle_Ceramic=(.134,.134,.131),M_Weathered_DorsalPlate=(.58,.562,.532)),
}
slots={name:'/Game/Survey/'+folder+'/MI_'+name for folder,group in palettes.items() for name in group}
tints={name:rgb for group in palettes.values() for name,rgb in group.items()}
def slot(name,path,hue):
    if name in slots:assert slots[name]==path
    slots[name]=path
    tints[name]=hue

def box(name,pos,size,mat,r=0.,rot=None):
    return shop.box(name,pos,size,mat,r,rot)
def pin(name,a,b,r,mat,n=12,edge=0.):
    return shop.tube(name,a,b,r,mat,n,edge)
def beam(name,a,b,w,d,mat,r=0.,up=(0,0,1)):
    a,b=Vector(a),Vector(b)
    x=(b-a).normalized();y=Vector(up).cross(x)
    if y.length<.001:y=Vector((0.,1.,0.)).cross(x)
    y.normalize()
    return box(name,(a+b)*.5,((b-a).length,w,d),mat,r,Matrix((x,y,x.cross(y))).transposed())
def sheet(name,xy,z0,z1,mat,r=0.):
    return shop.loft(name,[[(x,y,z) for x,y in xy] for z in (z0,z1)],mat,r)
def section(name,yz,x0,x1,mat,r=0.):
    return shop.loft(name,[[(x,y,z) for y,z in yz] for x in (x0,x1)],mat,r)
def rail(name,nodes,r,mat,n=8):
    """Mitered hollow-looking continuous tube with closed ends."""
    points=[Vector(p) for p in nodes]
    rings=[]
    last=None
    for i,p in enumerate(points):
        d1=(p-points[i-1]).normalized() if i else (points[1]-p).normalized()
        d2=(points[i+1]-p).normalized() if i+1<len(points) else d1
        along=(d1+d2).normalized()
        a=(last-along*along.dot(last)).normalized() if last is not None else along.orthogonal().normalized()
        b=along.cross(a)
        rings.append([tuple(p+r*(cos(tau*k/n)*a+sin(tau*k/n)*b)) for k in range(n)])
        last=a
    return shop.loft(name,rings,mat,0)
def rounded(w,d,r,n=3):
    corners=[]
    for j,(i,k) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
        for a in range(n+1):
            ang=pi*.5*(j+a/n)
            corners.append((i*(w*.5-r)+r*cos(ang),k*(d*.5-r)+r*sin(ang)))
    return corners
def turned(name,p,axis,profile,mat,n=24):
    a=Vector(axis).normalized()
    u=a.orthogonal().normalized()
    v=a.cross(u)
    return shop.loft(name,[[tuple(Vector(p)+a*h+r*(u*cos(tau*j/n)+v*sin(tau*j/n))) for j in range(n)] for h,r in profile],mat)

def begin(family):
    global output,objects,used
    shop.begin()
    output=BASE/family
    output.mkdir(exist_ok=True)
    objects={}
    used=set()
    bpy.context.scene.name=family
    bpy.context.scene.unit_settings.scale_length=1.
    bpy.context.scene.unit_settings.length_unit='METERS'
    bpy.context.scene.render.fps=24
    bpy.context.scene.display.shading.color_type='MATERIAL'
    bpy.context.scene.display.shading.show_cavity=True
    bpy.context.scene.display.shading.cavity_type='BOTH'
    bpy.context.scene.display.shading.show_object_outline=False

def part(label):
    global collection
    assert label not in objects
    bpy.ops.object.select_all(action='DESELECT')
    collection=bpy.data.collections.new(label)
    bpy.context.scene.collection.children.link(collection)
    bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection.children[label]

def close():
    name=collection.name
    vertices=[]
    for o in collection.objects:
        m=o.data
        assert o.type=='MESH' and len(m.polygons) and len(m.uv_layers)>0
        for s in m.materials:
            assert s.name in slots,s.name
            s.diffuse_color=(*tints[s.name],1.)
            used.add(s.name)
        vertices.extend(o.matrix_world@v.co for v in m.vertices)
        m.calc_loop_triangles()
        assert not m.validate(verbose=True,clean_customdata=False),o.name
        assert all(t.area>1.e-11 for t in m.loop_triangles),(name,o.name)
    objects[name]=[o for o in collection.objects]
    print(name,len(objects[name]),tuple(tuple(round(f(v[i] for v in vertices),4) for i in range(3)) for f in (min,max)))

def finish():
    family=output.name
    # Save the individual parts and radii in the source. Collapse only the export copy.
    bpy.ops.object.select_all(action='DESELECT')
    for n,c in enumerate(objects):
        bpy.data.collections[c].hide_render=n!=0
        bpy.data.collections[c].hide_viewport=n!=0
    bpy.ops.wm.save_as_mainfile(filepath=str(output/(family+'.blend')),compress=True)
    for c,group in objects.items():
        bpy.data.collections[c].hide_viewport=False
        bpy.context.view_layer.update()
        bpy.ops.object.select_all(action='DESELECT')
        bpy.context.view_layer.objects.active=group[0]
        for o in group:o.select_set(True)
        if len(group)>1:bpy.ops.object.join()
        obj=bpy.context.view_layer.objects.active
        obj.name=c
        bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
        m=obj.data
        bm=bmesh.new();bm.from_mesh(m)
        assert all(e.is_manifold for e in bm.edges),c
        bmesh.ops.triangulate(bm,faces=list(bm.faces),quad_method='BEAUTY',ngon_method='BEAUTY')
        bm.to_mesh(m);bm.free();m.update()
        m.calc_tangents()
        assert all(v.tangent.length>.5 and v.normal.length>.5 for v in m.loops),c
        m.free_tangents()
        bpy.ops.export_scene.fbx(filepath=str(output/(c+'.fbx')),axis_forward='-Y',axis_up='Z',use_selection=True,
            apply_unit_scale=True,mesh_smooth_type='FACE',use_triangles=True,add_leaf_bones=False,bake_anim=False)
    inspect=runpy.run_path(str(ROOT/'Tools/InspectBlenderExports.py'))['inspect_file']
    measured={}
    for name in sorted(objects):
        path=output/(name+'.fbx')
        stats=inspect(path)
        assert not stats['collision']
        for m in stats['surfaces']:
            assert m['triangles_with_uv_area']==m['triangles'],(name,'UV',m)
            assert max(map(abs,m['origin_m']))<1.e-5,m
        measured[path.name]=stats
    manifest=dict(root='.',measurements='Measurements.json',destination='/Game/Survey/Fieldwork',
        meshes={k:'none' for k in measured},materials={k:slots[k] for k in sorted(used)})
    for key,val in [('Meshes',manifest),('Measurements',dict(blender=bpy.app.version_string,files=measured))]:
        (output/(key+'.json')).write_text(json.dumps(val,indent=1,sort_keys=True)+'\n',encoding='utf-8')
    print('Fieldwork fabrication verified',family,len(measured),'assemblies')
