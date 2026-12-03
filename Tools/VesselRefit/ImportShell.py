"""Author UE static meshes and the airframe's paint, relief and finish material."""

import unreal as u
from pathlib import Path

src = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "ArtSource" / "Vessel"
dst = "/Game/Survey/Vessel"
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary


def load_file(name, extension, options=None):
    task = u.AssetImportTask()
    for k, v in dict(
        filename=str(src / (name + extension)),
        destination_path=dst,
        automated=True,
        replace_existing=True,
        save=True,
    ).items():
        task.set_editor_property(k, v)
    if options:
        task.options = options
    tools.import_asset_tasks([task])
    item = u.load_asset(dst + "/" + name)
    assert item is not None, name
    return item


m = (
    u.load_asset(dst + "/M_FlightShell")
    if u.EditorAssetLibrary.does_asset_exist(dst + "/M_FlightShell")
    else tools.create_asset("M_FlightShell", dst, u.Material, u.MaterialFactoryNew())
)
edit.delete_all_material_expressions(m)
m.set_editor_property("two_sided", True)
prop = u.MaterialProperty
for row, (suffix, kind) in enumerate(
    [
        ("Skin", u.MaterialSamplerType.SAMPLERTYPE_COLOR),
        ("Finish", u.MaterialSamplerType.SAMPLERTYPE_MASKS),
        ("Normal", u.MaterialSamplerType.SAMPLERTYPE_NORMAL),
    ]
):
    tex = load_file("T_FlightShell" + suffix, ".png")
    if row:
        tex.set_editor_property(
            "compression_settings",
            u.TextureCompressionSettings.TC_MASKS
            if row == 1
            else u.TextureCompressionSettings.TC_NORMALMAP,
        )
        tex.set_editor_property("srgb", False)
    u.EditorAssetLibrary.save_loaded_asset(tex, False)
    node = edit.create_material_expression(m, u.MaterialExpressionTextureSample, -500, row * 200)
    node.texture = tex
    node.sampler_type = kind
    outputs = (
        [("RGB", prop.MP_BASE_COLOR)]
        if row == 0
        else [("R", prop.MP_ROUGHNESS), ("G", prop.MP_METALLIC)]
        if row == 1
        else [("RGB", prop.MP_NORMAL)]
    )
    for channel, out in outputs:
        assert edit.connect_material_property(node, channel, out)
edit.recompile_material(m)
u.EditorAssetLibrary.save_loaded_asset(m, False)
armour = (
    u.load_asset(dst + "/M_FlightArmour")
    if u.EditorAssetLibrary.does_asset_exist(dst + "/M_FlightArmour")
    else tools.create_asset("M_FlightArmour", dst, u.Material, u.MaterialFactoryNew())
)
edit.delete_all_material_expressions(armour)
armour.set_editor_property("two_sided", True)
color = edit.create_material_expression(armour, u.MaterialExpressionConstant3Vector, -350, 0)
color.constant = u.LinearColor(0.044, 0.082, 0.123, 1)
assert edit.connect_material_property(color, "", prop.MP_BASE_COLOR)
metal = edit.create_material_expression(armour, u.MaterialExpressionConstant, -350, 140)
metal.r = 0.47
assert edit.connect_material_property(metal, "", prop.MP_METALLIC)
texture = edit.create_material_expression(armour, u.MaterialExpressionTextureSample, -550, 270)
texture.texture = u.load_asset(dst + "/T_ServiceRoughness")
texture.sampler_type = u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
mix = edit.create_material_expression(armour, u.MaterialExpressionLinearInterpolate, -220, 270)
for pin, value in (("A", 0.31), ("B", 0.62)):
    fraction = edit.create_material_expression(
        armour, u.MaterialExpressionConstant, -550, 390 if pin == "A" else 490
    )
    fraction.r = value
    assert edit.connect_material_expressions(fraction, "", mix, pin)
assert edit.connect_material_expressions(texture, "R", mix, "Alpha")
assert edit.connect_material_property(mix, "", prop.MP_ROUGHNESS)
edit.recompile_material(armour)
u.EditorAssetLibrary.save_loaded_asset(armour, False)
lamp = (
    u.load_asset(dst + "/M_PositionLight")
    if u.EditorAssetLibrary.does_asset_exist(dst + "/M_PositionLight")
    else tools.create_asset("M_PositionLight", dst, u.Material, u.MaterialFactoryNew())
)
edit.delete_all_material_expressions(lamp)
lamp.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
led = edit.create_material_expression(lamp, u.MaterialExpressionConstant3Vector, -250, 0)
led.constant = u.LinearColor(14.0, 0.18, 0.042, 1.0)
assert edit.connect_material_property(led, "", prop.MP_EMISSIVE_COLOR)
edit.recompile_material(lamp)
u.EditorAssetLibrary.save_loaded_asset(lamp, False)
u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
for part in ("Backbone", "PortFairing", "PortUpper", "PortLower", "StarboardUpper", "StarboardLower"):
    opt = u.FbxImportUI()
    opt.import_materials = False
    opt.import_textures = False
    opt.static_mesh_import_data.auto_generate_collision = False
    opt.static_mesh_import_data.generate_lightmap_u_vs = False
    mesh = load_file("SM_Flight" + part, ".fbx", opt)
    mesh.set_editor_property("allow_cpu_access", False)
    mesh.set_material(0, m)
    mesh.get_editor_property("body_setup").set_editor_property(
        "collision_trace_flag", u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
    )
    assert u.EditorAssetLibrary.save_loaded_asset(mesh, False)
    u.log("Flight shell " + part + " bounds " + str(mesh.get_bounding_box()))
