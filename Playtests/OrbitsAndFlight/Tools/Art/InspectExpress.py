"""Read the editable and exported car in Blender. Classify exposed sheet edges by material."""
from pathlib import Path
import sys,os,json,hashlib,collections
import bpy,bmesh
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[2]
version=sys.argv[sys.argv.index('--')+1]
source=root/'ArtSource/FieldService/MeridianExpress.blend'
fbx=source.with_suffix('.fbx')
dest=Path(os.environ['FIELDWORK_EVIDENCE'])/version/'Express.json'
assert version in ('Recovery','After') and dest.parent.is_dir()
def points(p):return [round(i,6) for i in p]
def inspect(obj):
    bm=bmesh.new()
    bm.from_mesh(obj.data)
    bm.transform(obj.matrix_world)
    bm.normal_update()
    materials=[s.name for s in obj.material_slots]
    slots=collections.Counter()
    edges=collections.Counter()
    nonmanifold=collections.Counter()
    degenerates=0
    for face in bm.faces:
        label=materials[face.material_index]
        slots[label]+=len(face.verts)-2
        if face.calc_area()<1.e-12:degenerates+=1
        for e in face.edges:
            if e.is_boundary:edges[label]+=1
            elif not e.is_manifold:nonmanifold[label]+=1
    opens=[e for e in bm.edges if e.is_boundary]
    attrs={'name':obj.name,'vertices':len(bm.verts),'triangles':sum(slots.values()),'materials':slots,
        'boundary_edges':edges,'other_open_sides':nonmanifold,'zero_area':degenerates}
    if len(opens)<=128 and opens:
        attrs['edges_m']=[list(map(lambda v:points(v.co),e.verts)) for e in opens]
    if len(bm.faces)<5:
        attrs['normals']=[points(f.normal) for f in bm.faces]
    bm.free()
    return attrs
bpy.ops.wm.open_mainfile(filepath=str(source))
source_parts=bpy.data.collections['Carriage and running gear'].objects
sheets=[]
for obj in source_parts:
    if obj.type!='MESH':continue
    check=inspect(obj)
    if check['boundary_edges'] or check['other_open_sides']:sheets.append(check)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.fbx_import(filepath=str(fbx))
exported=[inspect(o) for o in bpy.context.scene.objects if o.type=='MESH']
assert len(exported)==1
receipt={'blend':hashlib.sha256(source.read_bytes()).hexdigest(),'fbx':hashlib.sha256(fbx.read_bytes()).hexdigest(),
         'parts_with_open_edges':sheets,'delivered':exported[0]}
dest.write_text(json.dumps(receipt,indent=1,ensure_ascii=False)+'\n',encoding='utf-8')
print('Open sheets',len(sheets),'names',sorted({s['name'].split('.')[0] for s in sheets}))
print('FBX',exported[0]['triangles'],exported[0]['boundary_edges'],exported[0]['other_open_sides'],exported[0]['zero_area'])
