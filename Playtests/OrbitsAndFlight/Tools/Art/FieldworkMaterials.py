"""Unreal material constructors. Authored UV scale is metres unless noted."""
from pathlib import Path
import unreal as u
L=u.EditorAssetLibrary
E=u.MaterialEditingLibrary
P=u.MaterialProperty
C=u.CustomMaterialOutputType
T=u.MaterialSamplerType
folder='/Game/Survey/Fieldwork'
def asset(name):
    obj=L.load_asset(name)
    if obj is None:raise RuntimeError(name)
    return obj
def start(name,instanced=True):
    global mat
    path=folder+'/'+name
    mat=asset(path) if L.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    assert mat
    mat.set_editor_property('used_with_instanced_static_meshes',instanced)
    E.delete_all_material_expressions(mat)
    return mat
def node(cls,x,y,**properties):
    n=E.create_material_expression(mat,cls,x,y)
    assert n,cls
    for k,v in properties.items():n.set_editor_property(k,v)
    return n
def connect(source,target,pin,output=''):
    assert E.connect_material_expressions(source,output,target,pin),(source,target,pin)
def custom(code,inputs,dims,x,y):
    pins=[]
    for name in inputs:
        p=u.CustomInput()
        p.set_editor_property('input_name',name)
        pins.append(p)
    n=node(u.MaterialExpressionCustom,x,y,inputs=pins,code=code,output_type=getattr(C,'CMOT_FLOAT'+str(dims)))
    for key,src in inputs.items():
        if isinstance(src,tuple):connect(src[0],n,key,src[1])
        else:connect(src,n,key)
    return n
def prop(source,name,output=''):
    assert E.connect_material_property(source,output,getattr(P,'MP_'+name)),name
def scalar(amount,name,y=700):
    prop(node(u.MaterialExpressionConstant,-145,y,r=amount),name)
def sample(path,uv,typ,x,y):
    n=node(u.MaterialExpressionTextureSample,x,y,texture=asset(path),sampler_type=typ)
    connect(uv,n,'UVs')
    return n
def finish():
    E.recompile_material(mat)
    assert L.save_loaded_asset(mat,False),mat
    u.log('Fieldwork surface '+mat.get_path_name())
def interpolator(src,x,y):
    n=node(u.MaterialExpressionVertexInterpolator,x,y)
    connect(src,n,'VS')
    return n
def instance(index,default,x,y):
    n=node(u.MaterialExpressionPerInstanceCustomData3Vector,x,y,data_index=index,const_default_value=u.LinearColor(*default,1))
    return interpolator(n,x+235,y)
def coordinates(x=-1260,y=-540):
    return node(u.MaterialExpressionTextureCoordinate,x,y)
