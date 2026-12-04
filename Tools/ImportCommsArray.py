"""Import the L-44 FBX, physical collision hulls and three optical material slots."""
from pathlib import Path
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
name = "SM_MeridianCommsArray"
folder = "/Game/Survey/CommsArray"
tools = u.AssetToolsHelpers.get_asset_tools()
assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
prop = u.MaterialProperty
assets.make_directory(folder)


def finish(slot):
    asset_name = "M_" + slot
    path = folder + "/" + asset_name
    mat = (u.load_asset(path) if assets.does_asset_exist(path) else
           tools.create_asset(asset_name, folder, u.Material, u.MaterialFactoryNew()))
    edit.delete_all_material_expressions(mat)
    color = edit.create_material_expression(mat, u.MaterialExpressionVertexColor, -430, 0)
    if slot == "ArrayHull":
        assert edit.connect_material_property(color, "", prop.MP_BASE_COLOR)
        # A small amount of planetshine keeps the shaded metal readable above Meridian.
        ambient = edit.create_material_expression(mat, u.MaterialExpressionMultiply, -160, -110)
        bounce = edit.create_material_expression(mat, u.MaterialExpressionConstant, -430, -110)
        bounce.r = .12
        assert edit.connect_material_expressions(color, "", ambient, "A")
        assert edit.connect_material_expressions(bounce, "", ambient, "B")
        assert edit.connect_material_property(ambient, "", prop.MP_EMISSIVE_COLOR)
        metal = edit.create_material_expression(mat, u.MaterialExpressionConstant, -180, 110)
        metal.r = .48
        assert edit.connect_material_property(metal, "", prop.MP_METALLIC)
        for suffix, sampler, target in [
                ("Rough", u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, prop.MP_ROUGHNESS),
                ("Normal", u.MaterialSamplerType.SAMPLERTYPE_NORMAL, prop.MP_NORMAL)]:
            tile = edit.create_material_expression(mat, u.MaterialExpressionTextureSample, -430,
                                                  240 if suffix == "Rough" else 440)
            tile.texture = u.load_asset("/Game/Survey/OrbitalStation/T_Plate" + suffix)
            assert tile.texture
            tile.sampler_type = sampler
            assert edit.connect_material_property(tile, "R" if suffix == "Rough" else "RGB", target)
    else:
        mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
        field = slot == "ArrayField"
        if field:
            # Temporal coverage keeps the field see-through and uses the opaque
            # depth buffer at orbital distances, including the rear half behind the hull.
            mat.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
            mat.set_editor_property("two_sided", True)
            mat.set_editor_property("dither_opacity_mask", True)
            alpha = edit.create_material_expression(mat, u.MaterialExpressionConstant, -160, 140)
            alpha.r = .36
            assert edit.connect_material_property(alpha, "", prop.MP_OPACITY_MASK)
        glow = edit.create_material_expression(mat, u.MaterialExpressionMultiply, -165, 0)
        strength = edit.create_material_expression(mat, u.MaterialExpressionConstant, -430, 90)
        strength.r = .85 if field else 3.6
        assert edit.connect_material_expressions(strength, "", glow, "B")
        assert edit.connect_material_expressions(color, "", glow, "A")
        assert edit.connect_material_property(glow, "", prop.MP_EMISSIVE_COLOR)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False)
    return mat


materials = {slot: finish(slot) for slot in ("ArrayHull", "ArrayField", "ArrayLight")}
u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
opt = u.FbxImportUI()
opt.import_materials = opt.import_textures = False
opt.static_mesh_import_data.auto_generate_collision = False
opt.static_mesh_import_data.generate_lightmap_u_vs = False
opt.static_mesh_import_data.vertex_color_import_option = u.VertexColorImportOption.REPLACE
opt.static_mesh_import_data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
task = u.AssetImportTask()
task.filename = str(root / "ArtSource" / "CommsArray" / (name+".fbx"))
task.destination_path = folder
task.automated = task.replace_existing = task.save = True
task.options = opt
tools.import_asset_tasks([task])
mesh = u.load_asset(folder+"/"+name)
assert mesh and task.imported_object_paths
slots = mesh.get_editor_property("static_materials")
assert len(slots) == len(materials)
for i, slot in enumerate(slots):
    mesh.set_material(i, materials[str(slot.get_editor_property("imported_material_slot_name"))])
body = mesh.get_editor_property("body_setup")
assert body and len(body.get_editor_property("agg_geom").get_editor_property("convex_elems")) > 0
body.set_editor_property("collision_trace_flag", u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
box = mesh.get_bounding_box()
extent = box.max - box.min
assert max(abs(extent.x-112500),abs(extent.y-112500),abs(extent.z-186000)) < 2, extent
assert assets.save_loaded_asset(mesh, False)
u.log(f"L-44 imported, bounds in cm {extent}, materials and convex hulls verified.")
