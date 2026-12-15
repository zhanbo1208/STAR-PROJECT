"""Build the menu's real-time orrery. Run with UnrealEditor -ExecutePythonScript."""
from pathlib import Path
import unreal as u

directory = "/Game/Survey/Title"
name = "M_TitleSky"
path = directory + "/" + name
assets, edit = u.EditorAssetLibrary, u.MaterialEditingLibrary
m = u.load_asset(path) if assets.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(
    name, directory, u.Material, u.MaterialFactoryNew())
edit.delete_all_material_expressions(m)
m.set_editor_property("material_domain", u.MaterialDomain.MD_UI)
m.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)


def expr(cls, x, y):
    return edit.create_material_expression(m, cls, x, y)


def scalar(label, value, y):
    node = expr(u.MaterialExpressionScalarParameter, -660, y)
    node.set_editor_property("parameter_name", label)
    node.set_editor_property("default_value", value)
    return node


sky = expr(u.MaterialExpressionCustom, -330, 0)
inputs = {"UV": expr(u.MaterialExpressionTextureCoordinate, -660, -200),
          "Seconds": scalar("Seconds", 5, -60), "Aspect": scalar("Aspect", 1.7778, 80),
          "Dissolve": scalar("Dissolve", 1, 220)}
pins = []
for label in inputs:
    pin = u.CustomInput()
    pin.set_editor_property("input_name", label)
    pins.append(pin)
sky.set_editor_property("inputs", pins)
opacity = u.CustomOutput()
opacity.set_editor_property("output_name", "Coverage")
opacity.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT1)
sky.set_editor_property("additional_outputs", [opacity])
sky.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
sky.set_editor_property("code", (Path(__file__).parent / "SurfaceShaders" / "TitleSky.ush").read_text(encoding="utf-8"))
for label, node in inputs.items():
    assert edit.connect_material_expressions(node, "", sky, label)
assert edit.connect_material_property(sky, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
assert edit.connect_material_property(sky, "Coverage", u.MaterialProperty.MP_OPACITY)
edit.recompile_material(m)
assert assets.save_loaded_asset(m, False)
u.log("Built FARSTAR orrery")
