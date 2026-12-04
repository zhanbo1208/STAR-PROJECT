"""Install the close-range relief layer on the airframe's existing material slots."""

from pathlib import Path
import unreal as u


def install(dst, tooling):
    edit = u.MaterialEditingLibrary
    mat = u.load_asset(dst + "/M_FlightShell")
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property("two_sided", True)

    def node(kind, x, y):
        return edit.create_material_expression(mat, kind, x, y)

    def connect(a, output, b, pin):
        assert edit.connect_material_expressions(a, output, b, pin)

    tex = node(u.MaterialExpressionTextureObject, -750, 420)
    tex.texture = tooling
    pos = node(u.MaterialExpressionPreSkinnedPosition, -1000, 620)
    interpolated = node(u.MaterialExpressionVertexInterpolator, -720, 620)
    connect(pos, "", interpolated, "")
    uv = node(u.MaterialExpressionTextureCoordinate, -730, 800)
    depth = node(u.MaterialExpressionPixelDepth, -730, 940)
    sources = {"LocalCM": (interpolated, ""), "Tooling": (tex, ""), "AtlasUV": (uv, ""), "ViewDepth": (depth, "")}
    for row, (key, suffix, sampler) in enumerate(
        [("Paint", "Skin", "COLOR"), ("Finish", "Finish", "MASKS"), ("BaseNormal", "Normal", "NORMAL")]
    ):
        sample = node(u.MaterialExpressionTextureSample, -750, -400 + row * 235)
        sample.texture = u.load_asset(dst + "/T_FlightShell" + suffix)
        sample.sampler_type = getattr(u.MaterialSamplerType, "SAMPLERTYPE_" + sampler)
        sources[key] = (sample, "RGB")
    result = node(u.MaterialExpressionCustom, -190, 30)
    pins = []
    for name in sources:
        pin = u.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    result.set_editor_property("inputs", pins)
    outputs = []
    for name, kind in [("ReliefNormal", "FLOAT3"), ("Roughness", "FLOAT1"), ("Metallic", "FLOAT1")]:
        pin = u.CustomOutput()
        pin.set_editor_property("output_name", name)
        pin.set_editor_property("output_type", getattr(u.CustomMaterialOutputType, "CMOT_" + kind))
        outputs.append(pin)
    result.set_editor_property("additional_outputs", outputs)
    result.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
    result.set_editor_property("desc", "Painted flight panels and local tooling relief")
    result.set_editor_property("code", Path(__file__).with_name("HullFinish.ush").read_text())
    for name, (expr, output) in sources.items():
        connect(expr, output, result, name)
    for output, prop in [
        ("", "BASE_COLOR"),
        ("ReliefNormal", "NORMAL"),
        ("Roughness", "ROUGHNESS"),
        ("Metallic", "METALLIC"),
    ]:
        assert edit.connect_material_property(result, output, getattr(u.MaterialProperty, "MP_" + prop))
    edit.recompile_material(mat)
    assert u.EditorAssetLibrary.save_loaded_asset(mat, False)
