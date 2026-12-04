"""Create the cooked Meridian volume material. Run in the full Unreal Editor."""
import unreal as u

name = "M_BasinCloud"
folder = "/Game/Survey/Atmosphere"
asset = folder + "/" + name
edit = u.MaterialEditingLibrary
m = u.load_asset(asset) if u.EditorAssetLibrary.does_asset_exist(asset) else None
if m is None:
    m = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
else:
    edit.delete_all_material_expressions(m)
m.set_editor_property("used_with_volumetric_cloud", True)
m.set_editor_property("blend_mode", u.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("material_domain", u.MaterialDomain.MD_VOLUME)
m.set_editor_property("shading_model", u.MaterialShadingModel.MSM_DEFAULT_LIT)

def node(cls, x, y):
    return edit.create_material_expression(m, cls, x, y)

position = node(u.MaterialExpressionWorldPosition, -600, 0)
time = node(u.MaterialExpressionTime, -600, 140)
layer = node(u.MaterialExpressionCloudSampleAttribute, -600, 280)
density = node(u.MaterialExpressionCustom, -300, 0)
pins = []
for key in ["P", "Seconds", "LayerHeight"]:
    pin = u.CustomInput()
    pin.set_editor_property("input_name", key)
    pins.append(pin)
density.set_editor_property("inputs", pins)
density.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT1)
density.set_editor_property("code", """
// Kilometres, in a planet-centred frame. Continuous 3-D fields have no polar seam.
float3 km = P * .00001;
float h = saturate(LayerHeight);
float3 basin = normalize(float3(.89,.42,-.17));
float3 q = (km - basin*1505.) + float3(-.008,.003,0.) * Seconds;
struct Noise {
    float hash(float3 p) {
        p = frac(p*.1031);
        p += dot(p,p.yzx+33.33);
        return frac((p.x+p.y)*p.z);
    }
    float val(float3 p) {
        float3 a=floor(p), f=frac(p); f=f*f*(3.-2.*f);
        return lerp(lerp(lerp(hash(a), hash(a+float3(1,0,0)), f.x),
                         lerp(hash(a+float3(0,1,0)), hash(a+float3(1,1,0)), f.x), f.y),
                    lerp(lerp(hash(a+float3(0,0,1)), hash(a+float3(1,0,1)), f.x),
                         lerp(hash(a+float3(0,1,1)), hash(a+1.), f.x), f.y), f.z);
    }
};
Noise n;
float cover = n.val(q*.032+float3(5.2,8.1,2.7));
float clump = n.val(q*.23+3.4);
float edge = n.val(q*.79+7.6);
float weather=cover*.65+clump*.28+edge*.07;
float body=smoothstep(.455,.67,weather);
float crown=.27+.67*smoothstep(.45,.72,weather);
return .00065*body*smoothstep(.025,.17,h)*(1.-smoothstep(crown-.18,crown+.03,h));
""")
for src, key in [(position,"P"), (time,"Seconds")]:
    assert edit.connect_material_expressions(src,"",density,key)
assert edit.connect_material_expressions(layer,"NormAltitudeInLayer",density,"LayerHeight")
assert edit.connect_material_property(density,"",u.MaterialProperty.MP_SUBSURFACE_COLOR)
color = node(u.MaterialExpressionConstant3Vector, -300, -160)
color.set_editor_property("constant", u.LinearColor(.98,.985,.995,1))
assert edit.connect_material_property(color,"",u.MaterialProperty.MP_BASE_COLOR)
sun = node(u.MaterialExpressionVectorParameter, -600, 420)
sun.set_editor_property("parameter_name","DirectionToStar")
sun.set_editor_property("default_value",u.LinearColor(.58,.72,-.38,0.))
light = node(u.MaterialExpressionVectorParameter, -600, 550)
light.set_editor_property("parameter_name","Starlight")
light.set_editor_property("default_value",u.LinearColor(2.67,2.29,1.87,1.))
bounce = node(u.MaterialExpressionCustom, 20, 330)
pins = []
for key in ["P","Sun","Irradiance","Density","LayerHeight"]:
    pin = u.CustomInput()
    pin.set_editor_property("input_name",key)
    pins.append(pin)
bounce.set_editor_property("inputs",pins)
bounce.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT3)
bounce.set_editor_property("code","""
// Diffuse light from neighbouring sunlit droplets, inside the volume integral.
float mu=dot(normalize(P),normalize(Sun));
float heightKm=3.+4.*saturate(LayerHeight);
float horizon=-sqrt(2.*heightKm/1500.);
float visible=smoothstep(horizon-.012,horizon+.020,mu);
float airMass=rsqrt(max(mu,0.)*max(mu,0.)+.024);
float3 direct=Irradiance*exp(-float3(.045,.093,.190)*airMass);
float top=smoothstep(.06,.63,LayerHeight);
float edge=1.-smoothstep(.000035,.00050,Density);
float3 fill=Irradiance*float3(.016,.027,.046)*smoothstep(-.22,.18,mu);
return Density*(fill+direct*visible*(.028+.26*top+.13*edge));
""")
for src, output, key in [(position,"","P"),(sun,"RGB","Sun"),(light,"RGB","Irradiance"),(density,"","Density"),(layer,"NormAltitudeInLayer","LayerHeight")]:
    assert edit.connect_material_expressions(src,output,bounce,key)
assert edit.connect_material_property(bounce,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
advanced = node(u.MaterialExpressionVolumetricAdvancedMaterialOutput, 0, 180)
# UE's cloud convention uses negative g for forward scattering toward the observer.
advanced.set_editor_property("const_phase_g",-.58)
advanced.set_editor_property("const_phase_g2",.20)
advanced.set_editor_property("const_phase_blend",.18)
advanced.set_editor_property("multi_scattering_approximation_octave_count",1)
advanced.set_editor_property("ray_march_volume_shadow",False)
edit.recompile_material(m)
assert u.EditorAssetLibrary.save_loaded_asset(m,False)
u.log("MERIDIAN_CLOUD_SAVED")
