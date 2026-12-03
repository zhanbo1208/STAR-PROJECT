"""Import only the central freight building, its two UV channels and PBR resources."""
from pathlib import Path
import unreal as u

src=Path(__file__).resolve().parents[1]/"ArtSource/LogisticsCenter"
folder="/Game/Survey/Freight/Center"
assets=u.EditorAssetLibrary
assets.make_directory(folder)
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
def load_or_new(name,kind,factory):
    path=folder+"/"+name
    return u.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name,folder,kind,factory)

def import_file(path,options=None):
    task=u.AssetImportTask();task.filename=str(path);task.destination_path=folder
    task.automated=task.replace_existing=True
    if options:task.options=options
    tools.import_asset_tasks([task])
    obj=u.load_asset(folder+"/"+path.stem)
    assert obj,path
    return obj

sheets=[]
for name,comp,srgb in (("Color","TC_DEFAULT",True),("Normal","TC_NORMALMAP",False),
                        ("Masks","TC_MASKS",False),("Grain","TC_GRAYSCALE",False)):
    tex=import_file(src/f"T_Center_{name}.png")
    tex.set_editor_property("compression_settings",getattr(u.TextureCompressionSettings,comp))
    tex.set_editor_property("srgb",srgb)
    assets.save_loaded_asset(tex,False)
    sheets.append(tex)

mat=load_or_new("M_CenterAlloy",u.Material,u.MaterialFactoryNew())
# Stable expression names let repeated imports update the graph in place.
known={}
stack=[edit.get_material_property_input_node(mat,getattr(u.MaterialProperty,"MP_"+p)) for p in
       ("BASE_COLOR","NORMAL","METALLIC","ROUGHNESS","EMISSIVE_COLOR","AMBIENT_OCCLUSION")]
while stack:
    obj=stack.pop()
    if not obj:continue
    name=obj.get_editor_property("desc")
    if name in known:continue
    known[name]=obj
    stack.extend(edit.get_inputs_for_material_expression(mat,obj))
def node(kind,name,x,y):
    cls=getattr(u,"MaterialExpression"+kind)
    if isinstance(known.get(name),cls):return known[name]
    result=edit.create_material_expression(mat,cls,x,y)
    result.set_editor_property("desc",name)
    return result
def link(a,out,b,pin):assert edit.connect_material_expressions(a,out,b,pin)
def prop(a,out,p):assert edit.connect_material_property(a,out,getattr(u.MaterialProperty,"MP_"+p))
samples=[]
for i,(tex,mode) in enumerate(zip(sheets,("COLOR","NORMAL","MASKS","LINEAR_GRAYSCALE"))):
    sample=node("TextureSample","Sheet "+str(i),-1000,i*290)
    sample.set_editor_property("texture",tex)
    sample.set_editor_property("sampler_type",getattr(u.MaterialSamplerType,"SAMPLERTYPE_"+mode))
    samples.append(sample)
color,normal,masks,grain=samples
uv=node("TextureCoordinate","Metres",-1250,850);uv.set_editor_property("coordinate_index",1)
link(uv,"",grain,"UVs")
grain_scale=node("Multiply","Grain contrast",-740,930)
grain_scale.set_editor_property("const_b",.78);link(grain,"R",grain_scale,"A")
factor=node("Add","Grain neutral",-540,930);factor.set_editor_property("const_b",.61);link(grain_scale,"",factor,"A")
base=node("Multiply","Paint and grain",-310,0);link(color,"RGB",base,"A");link(factor,"",base,"B")
prop(base,"","BASE_COLOR");prop(normal,"RGB","NORMAL")
for ch,p in (("R","AMBIENT_OCCLUSION"),("G","ROUGHNESS"),("B","METALLIC")):prop(masks,ch,p)
ambient=node("Multiply","Bounced light",-520,360);ambient.set_editor_property("const_b",.24);link(masks,"R",ambient,"A")
lens=node("Multiply","Lamp luminance",-520,510);lens.set_editor_property("const_b",2.8);link(masks,"A",lens,"A")
strength=node("Add","Fixture and ambient",-300,420);link(ambient,"",strength,"A");link(lens,"",strength,"B")
glow=node("Multiply","Fixture tint",-90,360);link(strength,"",glow,"A");link(base,"",glow,"B")
prop(glow,"","EMISSIVE_COLOR")
mat.set_editor_property("used_with_instanced_static_meshes",True)
edit.recompile_material(mat);assert assets.save_loaded_asset(mat,False)

u.SystemLibrary.execute_console_command(None,"Interchange.FeatureFlags.Import.FBX 0")
options=u.FbxImportUI();options.import_materials=options.import_textures=False
options.reset_to_fbx_on_material_conflict=True
options.static_mesh_import_data.generate_lightmap_u_vs=False
options.static_mesh_import_data.auto_generate_collision=False
mesh=import_file(src/"SM_LogisticsCenter.fbx",options);mesh.set_material(0,mat)
mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag",u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
svc=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
lods=[]
# Hold the slender outer spines and the silhouette of the gallery at the last
# reduction. Re-test the natural switch near thirteen kilometres in the game.
for frac,screen in ((1.,1.),(.55,.34),(.26,.12),(.15,.035)):
    lod=u.StaticMeshReductionSettings();lod.percent_triangles=frac;lod.screen_size=screen;lods.append(lod)
opts=u.StaticMeshReductionOptions();opts.auto_compute_lod_screen_size=False;opts.reduction_settings=lods
svc.set_lods(mesh,opts)
assert svc.get_lod_count(mesh)==4
assert svc.get_num_uv_channels(mesh,0)==2
assert all(mesh.get_num_sections(i)==1 for i in range(4))
assert assets.save_loaded_asset(mesh,False)
print("CENTER_IMPORTED",mesh.get_bounds(),[svc.get_number_verts(mesh,i) for i in range(4)])
