"""Recreate the cabin in memory. Compare the evaluated meshes and all proxy hulls before writing FBX."""
import hashlib, json, os, sys, runpy
from pathlib import Path
import bpy
import numpy as np

sys.dont_write_bytecode=True
src=Path(__file__).resolve().parents[2]/"ArtSource/CrewCabin"
models=src.parents[2]/"Production/Modeling"
proposal='--proposal' in sys.argv
mechanisms='--mechanisms' in sys.argv
dest=Path(os.environ['FIELDWORK_EVIDENCE'])/sys.argv[-1]/('FairingFit.json' if proposal else 'LinkageFit.json' if mechanisms else 'CabinSources.json')
keys=json.loads((src/'Components.json').read_text())
rig=json.loads((src.parent/'FlightMechanisms/Components.json').read_text())
names=[*keys,*keys['CrewFuselage']['collision'],*[k for k in rig if k.startswith(('NosePort','NoseStarboard','AftPort','AftStarboard')) and k.endswith(('Leg','Shoe','Pad'))]]

doors=['StairBayDoor','GearWellDoor']
if mechanisms or '--with-bays' in sys.argv:names+=doors

def sha(data):
    return hashlib.sha256(data).hexdigest()
def signature(name):
    obj=bpy.data.objects.get(name)
    if not obj:return {}
    m=obj.data
    def stamp(arr,attribute,n,dtype='f'):
        buf=np.empty(n*len(arr),dtype)
        arr.foreach_get(attribute,buf)
        return sha(buf.tobytes())
    return dict(verts=len(m.vertices),polygons=len(m.polygons),
                geometry=stamp(m.vertices,'co',3),indices=stamp(m.loops,'vertex_index',1,'i'),
                material=stamp(m.polygons,'material_index',1,'i'),
                slots=[k.name for k in m.materials],uvs={u.name:stamp(u.uv,'vector',2) for u in m.uv_layers},
                transform=[list(row) for row in obj.matrix_world])
bpy.ops.wm.open_mainfile(filepath=str(src/'CrewCabin.blend'))
bpy.context.view_layer.update()
old={name:signature(name) for name in names}
sys.argv=['blender','--','--check-source']
env=runpy.run_path(str(src/'BuildCabin.py'))
bpy.context.view_layer.update()
new={name:signature(name) for name in names}
diff={k:[f for f in set(old[k])|set(new[k]) if old[k].get(f)!=new[k].get(f)] for k in names if old[k]!=new[k]}
deps=[models/"Shared/BlenderKit.py",models/"Ship/SurveyShip.blend",models/"Ship/SurfaceLibrary.json",
      src/"BuildCabin.py",src/"CrewCabin.blend",src/'Components.json',src/'CrewFuselage.fbx',
      *(src.parent/'SurveyCraft').glob('*.py'),src.parent/'SurveyCraft/Geometry.json']
summary=dict(inputs={k.name:sha(k.read_bytes()) for k in deps},mesh_count=len(names),original=old,
             evaluated={k:new[k] for k in diff},different=diff,
             unbuilt=[n for n in names if not new[n] or not old[n]],
             components=keys==env['kit'].exports,gear=rig==env['rig_manifest'],
             measurements=env['report']['checks'])
dest.write_text(json.dumps(summary,indent=2)+'\n')
print("Cabin rebuild",len(names),diff,summary['components'],summary['gear'])
if mechanisms:
    intended={'CrewFuselage','CrewStairHead','CrewStairFoot','CrewUpperRail','CrewLowerRail',*doors,
              *[n for n in rig if n.endswith(('Leg','Pad','Shoe'))]}
    assert set(diff)<=intended, set(diff)-intended
    assert set(summary['unbuilt'])<=set(doors)
    assert env['kit'].exports['CrewFuselage']['collision']==keys['CrewFuselage']['collision']
    for k,info in [*env['kit'].exports.items(),*env['rig_manifest'].items()]:
        old=(keys if k in keys else rig)[k]
        assert old['pivot_m']==info['pivot_m'],(k,info['pivot_m'],old['pivot_m'])
        if info!=old:print(k,info['triangles'],set(info['materials'])-set(old['materials']))
    print('Mechanisms proposal verified',len(diff),'changes in',len(names),'parts')
elif proposal:
    assert set(diff)=={'CrewFuselage'},diff
    assert not summary['unbuilt'] and summary['gear']
    oldpart=keys['CrewFuselage'].copy()
    mesh=env['kit'].exports['CrewFuselage'].copy()
    print('Hull triangles',oldpart.pop('triangles'),mesh.pop('triangles'))
    assert oldpart==mesh,(oldpart,mesh)
    scene=bpy.context.scene
    for o in scene.objects:o.hide_render=True
    for k in ('CrewFuselage','CrewHatch','CrewHandle'):
        o=bpy.data.objects[k]
        o.hide_render=False
        o.location=keys[k]['pivot_m']
    from mathutils import Vector
    camera=bpy.data.objects.new('Fit',bpy.data.cameras.new('Fit'))
    scene.collection.objects.link(camera)
    scene.camera=camera
    scene.render.engine='BLENDER_WORKBENCH'
    scene.render.image_settings.file_format='JPEG'
    scene.render.image_settings.quality=96
    scene.render.resolution_percentage=100
    scene.display.shading.light='STUDIO'
    scene.display.shading.color_type='MATERIAL'
    scene.display.shading.show_object_outline=False
    scene.display.shading.show_cavity=True
    scene.render.resolution_x=1080
    scene.render.resolution_y=620
    camera.data.angle=.998
    for k,eye,aim in [('aft',(-12.,-4.2,7.7),(-3.,-.2,1.5)),('root',(-3.1,-6.18,4.938),(-1.4,-1.859,1.64)),
                      ('bow',(5.78,-7.,4.7),(2.,-.8,1.59)),('top',(-1.293,0,12.),(-1.293,0,1.93))]:
        camera.location=eye
        camera.rotation_euler=(Vector(aim)-Vector(eye)).to_track_quat('-Z','Y').to_euler()
        if k=='top':camera.rotation_euler.z=-1.570796327
        scene.render.filepath=str(Path(os.environ['FIELDWORK_SCRATCH'])/('fit-'+k+'.jpg'))
        bpy.ops.render.render(write_still=True)
else:
    assert not diff and not summary['unbuilt'] and summary['components'] and summary['gear']
