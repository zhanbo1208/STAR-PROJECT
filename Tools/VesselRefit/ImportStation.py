"""Full UE editor -ExecutePythonScript. Refresh the finishes and the independent cockpit insert."""

from pathlib import Path
import sys
import unreal as u

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from HullMaterial import install

src = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "ArtSource" / "Vessel"
dst = "/Game/Survey/Vessel"
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary
props = u.MaterialProperty


def import_asset(name, extension, options=None):
    task = u.AssetImportTask()
    task.filename = str(src / (name + extension))
    task.destination_path = dst
    task.automated = task.replace_existing = task.save = True
    if options is not None:
        task.options = options
        task.replace_existing_settings = True
    tools.import_asset_tasks([task])
    assert task.imported_object_paths, name
    return u.load_asset(dst + "/" + name)


station = (
    u.load_asset(dst + "/M_StationSurface")
    if u.EditorAssetLibrary.does_asset_exist(dst + "/M_StationSurface")
    else tools.create_asset("M_StationSurface", dst, u.Material, u.MaterialFactoryNew())
)
edit.delete_all_material_expressions(station)
station.set_editor_property("two_sided", True)
spec = edit.create_material_expression(station, u.MaterialExpressionConstant, -400, 610)
spec.r = 0.20
assert edit.connect_material_property(spec, "", props.MP_SPECULAR)
for prefix in ("T_FlightShell", "T_PilotStation"):
    for row, suffix in enumerate(("Skin", "Finish", "Normal")):
        tex = import_asset(prefix + suffix, ".png")
        tex.set_editor_property("max_texture_size", 8192 if prefix == "T_FlightShell" else 2048)
        tex.set_editor_property(
            "mip_gen_settings",
            u.TextureMipGenSettings.TMGS_SHARPEN2
            if row == 0
            else u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
        )
        if row:
            tex.set_editor_property(
                "compression_settings",
                u.TextureCompressionSettings.TC_MASKS
                if row == 1
                else u.TextureCompressionSettings.TC_NORMALMAP,
            )
            tex.set_editor_property("srgb", False)
        assert u.EditorAssetLibrary.save_loaded_asset(tex, False)
        if prefix == "T_PilotStation":
            node = edit.create_material_expression(
                station, u.MaterialExpressionTextureSample, -400, row * 180
            )
            node.texture = tex
            node.sampler_type = (
                u.MaterialSamplerType.SAMPLERTYPE_COLOR,
                u.MaterialSamplerType.SAMPLERTYPE_MASKS,
                u.MaterialSamplerType.SAMPLERTYPE_NORMAL,
            )[row]
            for channel, prop in (
                [("RGB", props.MP_BASE_COLOR)],
                [("R", props.MP_ROUGHNESS), ("G", props.MP_METALLIC)],
                [("RGB", props.MP_NORMAL)],
            )[row]:
                assert edit.connect_material_property(node, channel, prop)
edit.recompile_material(station)
assert u.EditorAssetLibrary.save_loaded_asset(station, False)
tooling = import_asset("T_FlightTooling", ".png")
tooling.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_BC7)
tooling.set_editor_property("srgb", False)
assert u.EditorAssetLibrary.save_loaded_asset(tooling, False)
install(dst, tooling)
u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
opt = u.FbxImportUI()
opt.import_materials = opt.import_textures = False
opt.static_mesh_import_data.auto_generate_collision = False
opt.static_mesh_import_data.generate_lightmap_u_vs = False
opt.static_mesh_import_data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
mesh = import_asset("SM_PilotStation", ".fbx", opt)
subsystem = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
settings = subsystem.get_lod_build_settings(mesh, 0)
settings.set_editor_property("use_full_precision_u_vs", True)
settings.set_editor_property("use_high_precision_tangent_basis", True)
settings.set_editor_property("recompute_normals", False)
settings.set_editor_property("recompute_tangents", True)
settings.set_editor_property("use_mikk_t_space", True)
subsystem.set_lod_build_settings(mesh, 0, settings)
for i, slot in enumerate(mesh.get_editor_property("static_materials")):
    name = str(slot.get_editor_property("imported_material_slot_name"))
    folder = "/Game/Survey/Port" if name in ("M_IceLight", "M_AmberLight") else dst
    mat = u.load_asset(folder + "/" + name)
    assert mat, name
    mesh.set_material(i, mat)
mesh.get_editor_property("body_setup").set_editor_property(
    "collision_trace_flag", u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
)
assert u.EditorAssetLibrary.save_loaded_asset(mesh, False)
u.log("Pilot station bounds " + str(mesh.get_bounding_box()))
