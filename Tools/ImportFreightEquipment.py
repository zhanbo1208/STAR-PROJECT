"""Bind freight mesh finishes and build distance LODs using the full Unreal Editor."""
from pathlib import Path
import unreal as u
source = Path(__file__).resolve().parents[1] / "ArtSource" / "Freight"
folder = "/Game/Survey/Freight"
u.EditorAssetLibrary.make_directory(folder)
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary
oxide = u.load_asset(folder+"/M_Oxide") if u.EditorAssetLibrary.does_asset_exist(folder+"/M_Oxide") else None
if not oxide:
    oxide = tools.create_asset("M_Oxide", folder, u.Material, u.MaterialFactoryNew())
    def constant(prop, value):
        node = edit.create_material_expression(oxide,u.MaterialExpressionConstant, -240, int(value*200))
        node.set_editor_property("r",value)
        edit.connect_material_property(node,"",prop)
    tint = edit.create_material_expression(oxide,u.MaterialExpressionConstant3Vector,-640,0)
    tint.set_editor_property("constant",u.LinearColor(.34,.077,.025,1))
    brushed = edit.create_material_expression(oxide,u.MaterialExpressionTextureSample,-640,160)
    brushed.set_editor_property("texture",u.load_asset("/Game/Survey/Port/T_CivicCoating"))
    mix = edit.create_material_expression(oxide,u.MaterialExpressionMultiply,-240,0)
    edit.connect_material_expressions(tint,"",mix,"A")
    edit.connect_material_expressions(brushed,"RGB",mix,"B")
    edit.connect_material_property(mix,"",u.MaterialProperty.MP_BASE_COLOR)
    constant(u.MaterialProperty.MP_ROUGHNESS,.56)
    constant(u.MaterialProperty.MP_METALLIC,.29)
oxide.set_editor_property("used_with_instanced_static_meshes",True)
edit.recompile_material(oxide)
u.EditorAssetLibrary.save_loaded_asset(oxide,False)
mesh_editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
for path in sorted(source.glob("*.fbx")):
    task = u.AssetImportTask()
    task.filename, task.destination_path = str(path),folder
    task.automated = task.replace_existing = True
    options = u.FbxImportUI()
    options.import_materials = options.import_textures = False
    options.static_mesh_import_data.generate_lightmap_u_vs = True
    task.options = options
    tools.import_asset_tasks([task])
    mesh = u.load_asset(folder+"/"+path.stem)
    assert mesh
    for i, slot in enumerate(mesh.get_editor_property("static_materials")):
        name = str(slot.get_editor_property("imported_material_slot_name"))
        prefix = "/Game/Survey/Port/Transit/" if name in ("Graphite","Titanium") else "/Game/Survey/Port/"
        mat = oxide if name == "Oxide" else u.load_asset(prefix+"M_"+name)
        assert mat, name
        mesh.set_material(i,mat)
    # The crane portal, equipment legs and door recesses remain open to pedestrians.
    mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag",u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    levels = []
    for fraction,screen in ((1.,1.),(.43,.32),(.12,.09)):
        lod=u.StaticMeshReductionSettings()
        lod.percent_triangles, lod.screen_size = fraction,screen
        levels.append(lod)
    reduction=u.StaticMeshReductionOptions()
    reduction.reduction_settings=levels
    reduction.auto_compute_lod_screen_size=False
    mesh_editor.set_lods(mesh,reduction)
    assert u.EditorAssetLibrary.save_loaded_asset(mesh,False)
    print("FREIGHT_MESH",path.stem,mesh.get_bounds().box_extent)
