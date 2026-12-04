import unreal as u
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
def material(name):
    return tools.create_asset(name,"/Game/Survey",u.Material,u.MaterialFactoryNew())
def expr(m,cls,x,y):
    return edit.create_material_expression(m,cls,x,y)
def connect(node,output,other,input_name):
    assert edit.connect_material_expressions(node,output,other,input_name), input_name
def save(m):
    edit.recompile_material(m)
    assert u.EditorAssetLibrary.save_loaded_asset(m,False)
E=u.MaterialEditingLibrary
def make(m,cls,x,y): return E.create_material_expression(m,cls,x,y)
def custom(m,code,ins,x,y):
    c=make(m,u.MaterialExpressionCustom,x,y)
    inputs=[]
    for key,node,out in ins:
        i=u.CustomInput(); i.set_editor_property("input_name",key); inputs.append(i)
    c.set_editor_property("inputs",inputs)
    c.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT3)
    c.set_editor_property("code",code)
    for key,node,out in ins: assert E.connect_material_expressions(node,out,c,key) or E.connect_material_expressions(node,"",c,key), (key,out)
    return c
def stellar_material(name):
    m=u.load_asset("/Game/Survey/"+name) if u.EditorAssetLibrary.does_asset_exist("/Game/Survey/"+name) else material(name)
    edit.delete_all_material_expressions(m)
    m.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    return m

m=stellar_material("M_Photosphere")
normal=expr(m,u.MaterialExpressionPixelNormalWS,-600,0)
eye=expr(m,u.MaterialExpressionCameraVectorWS,-600,160)
time=expr(m,u.MaterialExpressionTime,-600,320)
disc=custom(m,"""
float3 n=normalize(N);
float mu=saturate(dot(n,normalize(ViewDir)));
float3 p=n*38.0+Seconds*float3(.012,-.007,.004);
float granules=sin(p.x+sin(p.z))*sin(p.y+sin(1.4*p.x))*sin(.7*p.z+p.y);
float limb=.69+.31*sqrt(mu);
return float3(52.,42.,32.)*limb*(1.+.035*granules);
""",[("N",normal,""),("ViewDir",eye,""),("Seconds",time,"")],-300,0)
assert edit.connect_material_property(disc,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
save(m)

m=stellar_material("M_StellarHalo")
m.set_editor_property("blend_mode",u.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("translucency_pass",u.MaterialTranslucencyPass.MTP_BEFORE_DOF)
m.set_editor_property("two_sided",True)
m.set_editor_property("use_translucency_vertex_fog",True)
m.set_editor_property("compute_fog_per_pixel",True)
m.set_editor_property("apply_cloud_fogging",True)
uv=expr(m,u.MaterialExpressionTextureCoordinate,-600,0)
extent=expr(m,u.MaterialExpressionScalarParameter,-600,160)
extent.set_editor_property("parameter_name","ExtentInRadii")
extent.set_editor_property("default_value",8.)
extent.set_editor_property("use_custom_primitive_data",True)
extent.set_editor_property("primitive_data_index",0)
visibility=expr(m,u.MaterialExpressionScalarParameter,-600,320)
visibility.set_editor_property("parameter_name","VisiblePhotosphere")
visibility.set_editor_property("default_value",1.)
visibility.set_editor_property("use_custom_primitive_data",True)
visibility.set_editor_property("primitive_data_index",1)
halo=custom(m,"""
// The angular profile follows the stellar radius at every orbit and field of view.
float r=length(2.*UV-1.)*Extent;
float d=max(0.,r-1.);
float3 rim=float3(2.55,.89,.23)*exp2(-3.5*d);
float3 aureole=float3(.50,.155,.038)*exp2(-1.25*d);
float3 wings=float3(.135,.045,.014)*exp2(-.69*d);
return (rim+aureole+wings)*lerp(.025,1.,Visible)*(1.-smoothstep(Extent*.72,Extent,r));
""",[("UV",uv,""),("Extent",extent,""),("Visible",visibility,"")],-300,0)
assert edit.connect_material_property(halo,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
opacity=expr(m,u.MaterialExpressionConstant,-300,260)
opacity.set_editor_property("r",1.)
assert edit.connect_material_property(opacity,"",u.MaterialProperty.MP_OPACITY)
save(m)
u.log("STELLAR_MATERIALS_SAVED")

if not u.EditorAssetLibrary.does_asset_exist("/Game/Survey/M_Regolith"):
    m=material("M_Regolith")
    v=make(m,u.MaterialExpressionVertexColor,-650,-300)
    p=make(m,u.MaterialExpressionWorldPosition,-650,0)
    color=custom(m,"""
    float3 q=P*.0018;
    float tone=0, amp=.55;
    for(int o=0;o<4;o++){
        float3 cell=floor(q), f=frac(q); f=f*f*(3-2*f);
        float value=0;
        for(int k=0;k<8;k++){
            float3 b=float3(k&1,(k>>1)&1,(k>>2)&1);
            float h=frac(sin(dot(cell+b,float3(12.3,51.9,83.7)))*5386.25);
            float3 w=lerp(1-f,f,b); value+=h*w.x*w.y*w.z;
        }
        tone+=amp*value; amp*=.5; q=q*2.17+4.7;
    }
    return Albedo*(.53+1.12*tone);
    """,[("P",p,"XYZ"),("Albedo",v,"")],-300,-100)
    assert E.connect_material_property(color,"",u.MaterialProperty.MP_BASE_COLOR)
    ambient=custom(m,"return Albedo*float3(.048,.063,.092);",[("Albedo",color,"")],-120,110)
    assert E.connect_material_property(ambient,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    r=make(m,u.MaterialExpressionConstant,-120,280);r.set_editor_property("r",.94)
    E.connect_material_property(r,"",u.MaterialProperty.MP_ROUGHNESS)
    E.recompile_material(m);assert u.EditorAssetLibrary.save_loaded_asset(m,False)

if not u.EditorAssetLibrary.does_asset_exist("/Game/Survey/M_DeepSky"):
    m=material("M_DeepSky")
    m.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided",True)
    m.set_editor_property("is_sky",True)
    d=make(m,u.MaterialExpressionCameraVectorWS,-500,0)
    sky=custom(m,"""
    float3 n=normalize(-Ray);
    float3 a=abs(n);
    float2 uv; float face;
    if(a.x>a.y && a.x>a.z){ uv=n.yz/a.x; face=sign(n.x); }
    else if(a.y>a.z){ uv=n.xz/a.y; face=2*sign(n.y); }
    else{ uv=n.xy/a.z; face=3*sign(n.z); }
    float2 p=uv*75.;
    float2 cell=floor(p)+face*177.;
    float3 h=frac(sin(float3(dot(cell,float2(18.17,79.9)),dot(cell,float2(55.3,11.1)),dot(cell,float2(7.13,61.23))))*4376.53);
    float2 offset=frac(p)-(.18+.64*h.xy);
    float dist=length(offset);
    float aa=clamp(length(fwidth(p))*.55,.022,.14);
    float star=exp(-dist*dist/(aa*aa)) * smoothstep(.94,.995,h.z);
    return float3(.0015,.0026,.006)+lerp(float3(.6,.75,1.),float3(1.,.86,.66),h.x)*star*(.3+h.y*.7);
    """,[("Ray",d,"")],-200,0)
    assert E.connect_material_property(sky,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    E.recompile_material(m); assert u.EditorAssetLibrary.save_loaded_asset(m,False)
