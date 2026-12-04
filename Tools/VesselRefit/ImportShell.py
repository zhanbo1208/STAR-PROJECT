"""Author UE static meshes and the airframe's paint, relief and finish material."""

import unreal as u
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from HullMaterial import install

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


if not u.EditorAssetLibrary.does_asset_exist(dst + "/M_FlightShell"):
    tools.create_asset("M_FlightShell", dst, u.Material, u.MaterialFactoryNew())
prop = u.MaterialProperty
for row, suffix in enumerate(("Skin", "Finish", "Normal")):
    tex = load_file("T_FlightShell" + suffix, ".png")
    tex.set_editor_property("max_texture_size", 8192)
    tex.set_editor_property(
        "mip_gen_settings",
        u.TextureMipGenSettings.TMGS_SHARPEN2 if row == 0 else u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
    )
    if row:
        tex.set_editor_property(
            "compression_settings",
            u.TextureCompressionSettings.TC_MASKS if row == 1 else u.TextureCompressionSettings.TC_NORMALMAP,
        )
        tex.set_editor_property("srgb", False)
    u.EditorAssetLibrary.save_loaded_asset(tex, False)
tooling = load_file("T_FlightTooling", ".png")
tooling.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_BC7)
tooling.set_editor_property("srgb", False)
u.EditorAssetLibrary.save_loaded_asset(tooling, False)
install(dst, tooling)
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
from ImportFlightMeshes import import_airframe

import_airframe()
