"""Add vertex-only, centreline collapse to the station plating for detail batches."""
import unreal as u

edit=u.MaterialEditingLibrary

def add_collapse(m):
    if edit.get_material_property_input_node(m,u.MaterialProperty.MP_WORLD_POSITION_OFFSET):
        return
    def node(cls,x,y):
        return edit.create_material_expression(m,cls,x,y)
    uv1=node(u.MaterialExpressionTextureCoordinate,-820,740)
    uv2=node(u.MaterialExpressionTextureCoordinate,-820,920)
    uv1.set_editor_property("coordinate_index",1)
    uv2.set_editor_property("coordinate_index",2)
    mask=node(u.MaterialExpressionComponentMask,-620,920)
    mask.set_editor_property("r",True)
    assert edit.connect_material_expressions(uv2,"",mask,"")
    xyz=node(u.MaterialExpressionAppendVector,-420,820)
    assert edit.connect_material_expressions(uv1,"",xyz,"A")
    assert edit.connect_material_expressions(mask,"",xyz,"B")
    world=node(u.MaterialExpressionTransform,-220,820)
    world.set_editor_property("transform_source_type",u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    world.set_editor_property("transform_type",u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    assert edit.connect_material_expressions(xyz,"",world,"")
    gain=node(u.MaterialExpressionScalarParameter,-220,1020)
    gain.set_editor_property("parameter_name","Collapse")
    mult=node(u.MaterialExpressionMultiply,30,830)
    assert edit.connect_material_expressions(world,"",mult,"A")
    assert edit.connect_material_expressions(gain,"",mult,"B")
    assert edit.connect_material_property(mult,"",u.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    edit.recompile_material(m)
    assert u.EditorAssetLibrary.save_loaded_asset(m,False)


if __name__=="__main__":
    base="/Game/Survey/OrbitalStation/M_StationPlate"
    path="/Game/Survey/OrbitalStation/M_StationDetail"
    add_collapse(u.load_asset(path) if u.EditorAssetLibrary.does_asset_exist(path) else u.EditorAssetLibrary.duplicate_asset(base,path))

