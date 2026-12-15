"""Use the production skeleton, no collision or animation assets. Full-editor only."""
import unreal as u
import json,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[2]
folder='/Game/Survey/Fieldwork'
src=root/'ArtSource/Fieldwork/Casts/SurveyorShade.fbx'
out=root/'Build/Fieldwork/Evidence/After'
record=json.loads((out/'SuitShade.json').read_text())
assert hashlib.sha256(src.read_bytes()).hexdigest()==record['sha256']
u.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
main=u.load_asset('/Game/Survey/Crew/Surveyor')
skel=main.get_editor_property('skeleton')
options=u.FbxImportUI()
options.automated_import_should_detect_type=False
options.mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH
options.import_as_skeletal=True
options.import_mesh=True
options.import_materials=False
options.import_textures=False
options.import_animations=False
options.skeleton=skel
options.skeletal_mesh_import_data.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
options.create_physics_asset=False
task=u.AssetImportTask()
task.filename=str(src)
task.destination_path=folder
task.destination_name=src.stem
task.automated=True
task.replace_existing=True
task.save=False
task.options=options
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh=u.load_asset(folder+'/'+src.stem)
assert isinstance(mesh,u.SkeletalMesh) and task.imported_object_paths
assert mesh.get_editor_property('skeleton')==skel
assert not mesh.get_editor_property('physics_asset')
ed=u.get_editor_subsystem(u.SkeletalMeshEditorSubsystem)
mats=mesh.get_editor_property('materials')
assert len(mats)==1
mats[0].material_interface=u.load_asset('/Game/Survey/Crew/MI_Fabric_SuitOuter')
mesh.set_editor_property('materials',mats)
if ed.get_lod_count(mesh)<4:assert ed.regenerate_lod(mesh,4,False,False)
levels=[dict(vertices=ed.get_num_verts(mesh,i),sections=ed.get_num_sections(mesh,i)) for i in range(ed.get_lod_count(mesh))]
u.log('Fieldwork suit projection '+str(levels))
assert len(levels)==4 and all(item['sections']==1 for item in levels)
assert all(0<b['vertices']<a['vertices'] for a,b in zip(levels,levels[1:]))
assert u.EditorAssetLibrary.save_loaded_asset(mesh,False)
(out/'Imports/SurveyorShade.json').write_text(json.dumps({'asset':mesh.get_path_name(),'skeleton':skel.get_path_name(),'levels':levels,
    'source_sha256':record['sha256']},indent=1)+'\n')
