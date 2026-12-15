"""Unreal Editor Python pass for Blocks.py exports and the station surface shaders."""
from pathlib import Path
import runpy
import unreal as u

root=Path(__file__).resolve().parents[2]
ginkgo="-Ginkgo" in u.SystemLibrary.get_command_line()
district="Ginkgo" if ginkgo else "Blocks"
source=root/"ArtSource/OrbitalStation/City"/district
folder="/Game/Survey/OrbitalStation/City/"+district
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
prop=u.MaterialProperty
lib.make_directory(folder)
assets=u.AssetToolsHelpers.get_asset_tools()
meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)

# Linear reflectance. The two UV sets separate the swatch index from the size
# of a brush mark. Keep the large-scale grain with the object as the wheel spins.
index="""
    float2 atlas=ST*float2(8,4);
    int id=clamp(int(floor(atlas.x)+8*floor(atlas.y)),0,35);
    float2 panel=saturate((frac(atlas)-.08)/.84);
    float2 p=Metres;
    float2 blur=fwidth(p);
    float2 cells=floor(p*float2(27,226));
    float grain=frac(52.982*frac(dot(cells,float2(.06711,.00584))))-.5;
    grain*=saturate(1-110*blur.y);
    float mottling=0;
    [unroll] for (int layer=0;layer<3;++layer) {
        float scale=layer==0?1.87:layer==1?14.3:79.1;
        float2 uv=p*scale;
        float2 w=frac(uv);
        w=w*w*(3.-2.*w);
        float4 hash=floor(uv).x+317.*floor(uv).y+float4(0,1,317,318);
        hash=frac(52.982*frac(hash*.06711));
        mottling+=(lerp(lerp(hash.x,hash.y,w.x),lerp(hash.z,hash.w,w.x),w.y)-.5)
                    *saturate(1.-scale*max(blur.x,blur.y));
    }
"""
color=index+"""
    static const float3 swatch[32]={
        float3(.69,.69,.62),float3(.42,.49,.49),float3(.17,.22,.24),float3(.058,.081,.094),
        float3(.33,.20,.104),float3(.57,.316,.132),float3(.262,.098,.044),float3(.013,.023,.03),
        float3(.048,.245,.24),float3(.045,.122,.091),float3(.465,.117,.065),float3(.82,.39,.055),
        float3(.48,.69,.69),float3(.245,.049,.046),float3(.045,.092,.17),float3(.575,.484,.35),
        float3(.032,.087,.116),float3(.26,.82,.85),float3(1.,.61,.235),float3(.84,.95,1.),
        float3(.073,.26,.32),float3(.072,.096,.11),float3(.58,.529,.438),float3(.56,.219,.117),
        float3(.043,.203,.082),float3(.197,.312,.059),float3(.072,.36,.166),float3(.148,.065,.032),
        float3(.665,.704,.644),float3(.059,.322,.25),float3(.584,.354,.139),float3(.91,.47,.098)
    };
    float3 c=swatch[min(id,31)];
    float a=p.y*260+2.8*sin(p.x*4+p.y*37)+1.1*sin(66*p.y);
    float rib=saturate(1-35*blur.y);
    float2 rim=min(panel,1-panel);
    float edge=smoothstep(0.,.041,min(rim.x,rim.y));
    c*=.81+.19*edge+.11*grain+.087*mottling;
    if (id<16 || id>21)c=lerp(c,dot(c,float3(.30,.54,.16)).xxx,.146)*.81;
    if (id==5 || id==6 || id==27)
        c*=.91+.083*sin(a*.17)*rib+.155*sin(a)*saturate(1-130*blur.y)+.17*grain;
    if (id==16)
        c*=.70+.61*panel.y+.42*smoothstep(.3,.33,panel.y)*smoothstep(-.59,-.40,-panel.y);
    if (id==20) {
        float row=floor(panel.y*13);
        float progress=frac(.123+row*.678);
        float strip=step(.38,frac(panel.y*13))*step(.08,panel.x)*step(panel.x,.22+.71*progress);
        float chart=step(.44,panel.x)*step(panel.x,.95)*step(panel.y,.56)*step(.092,panel.y);
        float level=.30+.099*sin(23*panel.x)+.058*sin(57*panel.x);
        float trace=1.-smoothstep(.008,.022,abs(panel.y-level));
        float grid=step(.92,frac(panel.x*21.))+step(.96,frac(panel.y*14.));
        c=lerp(float3(.012,.05,.078),lerp(float3(.16,.72,.81),float3(1,.60,.24),step(.85,progress)),strip);
        c=lerp(c,float3(.013,.065,.085)+.041*grid+trace*float3(.41,.77,.62),chart);
    }
    if (id==21) c*=.87+.61*rib*sin(205*p.y);
    if (id==22) c*=.96+.36*grain;
    if (id>=24 && id<=26) {
        float vein=1-smoothstep(.012,.039,abs(panel.y-.5));
        c*=float3(.65,.51,.35)*(.56+.54*panel.y+.18*panel.x+.23*vein);
    }
    float2 sections=p/float2(1.34,.67);
    float2 filterSize=max(fwidth(sections),.0001);
    if (id>=32) {
        bool boards=id==32;
        float2 tile=boards?p/float2(2.12,.269):sections;
        float2 fw=boards?blur/float2(2.12,.269):filterSize;
        tile.x+=boards?frac(floor(tile.y)*.38196):0.;
        float2 gap=.5-abs(frac(tile)-.5);
        float2 cut=saturate(.5+(.004-gap)/max(fw,.0001))*saturate(.021/max(fw,.0001));
        float slab=frac(52.982*frac(dot(floor(tile),float2(.06711,.00584))));
        c=boards?float3(.119,.062,.032):id==33?float3(.084,.114,.128):
          id==34?float3(.054,.069,.078):float3(.085,.128,.102);
        c*=.77+slab*(boards?.34:.138)+.13*grain-.6*max(cut.x,cut.y)+.14*mottling;
        if (boards)c*=1+.145*sin(a*.212)*rib+.096*sin(12.24*a)*saturate(1-310*blur.y);
        if (id==34) {
            float stripe=1-smoothstep(.027,.053,abs(abs(p.x)-2.05));
            float dock=1-smoothstep(.028,.047,abs(abs(p.x)-90.55));
            c=lerp(c,float3(.52,.25,.053),saturate(stripe+dock));
        }
    } else if (id==0 || id==1 || id==2 || id==3 || id==14) {
        float2 d=.5-abs(frac(sections)-.5);
        float2 lip=saturate(.5+(.002-d)/filterSize)*saturate(.012/filterSize);
        float bolt=saturate((.014-length(d-float2(.036,.071)))*510.)*saturate(1-34*filterSize.x);
        c*=.925-.267*max(lip.x,lip.y)-.49*bolt;
    }
    return c;
"""
response=index+"""
    bool alloy=id==2 || id==3 || id==4 || id==23 || id==30;
    float metal=alloy?.65:(id==16?.46:.046);
    float gloss=alloy?.35:(id==16?.18:(id==22?.92:.564));
    float emission=id==18?2.12:(id==17 || id==19?2.61:(id==20?1.11:(id==31?.88:.081)));
    return float3(saturate(gloss+grain*.121+.12*mottling),metal,emission);
"""

# ST is continuous in metres over the annular skin. A filtered staggered joint
# and its highlight disappear together below pixel size, including edge-on.
plates="""
    float2 cell=ST / float2(26.,10.);
    float2 footprint=max(fwidth(cell),.00001);
    cell.x+=frac(floor(cell.y)*.381966);
    float2 d=.5-abs(frac(cell)-.5);
    float2 halfwidth=float2(.00135,.0034);
    float2 crease=saturate(.5+(halfwidth-d)/footprint)*saturate(2.4*halfwidth/footprint);
    float seam=max(crease.x,crease.y);
    float2 lip=saturate(.5+(halfwidth*3.1-d)/footprint)*saturate(4.*halfwidth/footprint);
    float joint=max(lip.x,lip.y)-seam;
    float unit=frac(52.982*frac(dot(floor(cell),float2(.06711,.00584))))-.5;
    float2 scratch=floor(ST*float2(7,141));
    float brush=(frac(52.982*frac(dot(scratch,float2(.06711,.00584))))-.5)*saturate(1-95*fwidth(ST.y));
    float hatch=1-smoothstep(.035,.042,length((frac(cell)-float2(.094,.145))*float2(2.6,1)));
    hatch*=saturate(1.-25.*max(footprint.x,footprint.y))*step(.38,unit);
"""
skin=plates+"""
    float3 coat=lerp(Tint.rgb,float3(.61,.63,.62),.076);
    float ochre=saturate((Tint.r-Tint.g)*2.2);
    coat=lerp(coat,float3(.57,.289,.114),ochre*.49);
    float variation=sin(ST.y*.053+sin(ST.x*.031))*.006;
    return coat*(.909+.018*unit+.09*brush-.39*seam+.14*joint-.22*hatch+variation);
"""
skin_response=plates+"""
    return float3(.412+.018*unit+.078*brush+.145*seam,.57-.37*seam,.071);
"""
floor_color="""
    float2 cell=ST*float2(1.25,2.5);
    float2 fw=max(fwidth(cell),.00001);
    float2 gap=.5-abs(frac(cell)-.5);
    float2 s=saturate(.5+(float2(.001,.002)-gap)/fw)*saturate(.013/fw);
    float wash=frac(52.982*frac(dot(floor(cell),float2(.06711,.00584))));
    float grain=frac(52.982*frac(dot(floor(ST*371.),float2(.06711,.00584))));
    float bolt=saturate(.5+(.004-length(gap*float2(1.,.5)-float2(.011,.011)))/max(fw.x,.0001))*saturate(.009/fw.x);
    float recess=1.-smoothstep(.006,.010,min(gap.x,gap.y*.5));
    return (Tint.rgb*.81+float3(.011,.016,.017))*(.932+.066*wash-.38*max(s.x,s.y)-.47*bolt
           -.125*recess*saturate(.009/fw.x)+.104*(grain-.5)*saturate(1.-281*fwidth(ST.x)));
"""


def shader(name,albedo,controls,model=False):
    path=folder+"/"+name
    if lib.does_asset_exist(path):
        mat=u.load_asset(path)
        rgb=edit.get_material_property_input_node(mat,prop.MP_BASE_COLOR)
        if isinstance(rgb,u.MaterialExpressionMultiply):
            rgb=next(n for n in edit.get_inputs_for_material_expression(mat,rgb) if isinstance(n,u.MaterialExpressionCustom))
        rough=edit.get_material_property_input_node(mat,prop.MP_ROUGHNESS)
        orm=edit.get_inputs_for_material_expression(mat,rough)[0]
        rgb.set_editor_property("code",albedo)
        orm.set_editor_property("code",controls)
    else:
        mat=assets.create_asset(name,folder,u.Material,u.MaterialFactoryNew())

        def node(cls,x,y,**kwargs):
            n=edit.create_material_expression(mat,cls,x,y)
            for k,v in kwargs.items(): n.set_editor_property(k,v)
            return n

        def link(src,out,pin):
            assert edit.connect_material_expressions(src,"",out,pin)

        def custom(code,y):
            inputs=[]
            for key in ("ST","Metres" if model else "Tint"):
                pin=u.CustomInput()
                pin.set_editor_property("input_name",key)
                inputs.append(pin)
            n=node(u.MaterialExpressionCustom,-590,y,inputs=inputs,
                   output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,code=code)
            link(uv,n,"ST")
            link(other,n,"Metres" if model else "Tint")
            return n

        uv=node(u.MaterialExpressionTextureCoordinate,-928,-45)
        other=(node(u.MaterialExpressionTextureCoordinate,-928,231,coordinate_index=1)
               if model else node(u.MaterialExpressionVertexColor,-928,247))
        rgb=custom(albedo,-145)
        orm=custom(controls,215)
        assert edit.connect_material_property(rgb,"",prop.MP_BASE_COLOR)
        for i,channel in enumerate([prop.MP_ROUGHNESS,prop.MP_METALLIC,prop.MP_EMISSIVE_COLOR]):
            mask=node(u.MaterialExpressionComponentMask,-298,175+i*142,r=i==0,g=i==1,b=i==2,a=False)
            link(orm,mask,"")
            if i==2:
                emit=node(u.MaterialExpressionMultiply,-68,481)
                link(mask,emit,"A")
                link(rgb,emit,"B")
                mask=emit
            assert edit.connect_material_property(mask,"",channel)
    if model:
        if isinstance(edit.get_material_property_input_node(mat,prop.MP_BASE_COLOR),u.MaterialExpressionCustom):
            contact=edit.create_material_expression(mat,u.MaterialExpressionVertexColor,-514,-387)
            surface=edit.create_material_expression(mat,u.MaterialExpressionMultiply,-248,-125)
            assert edit.connect_material_expressions(contact,"",surface,"A")
            assert edit.connect_material_expressions(rgb,"",surface,"B")
            assert edit.connect_material_property(surface,"",prop.MP_BASE_COLOR)
            glow=edit.get_material_property_input_node(mat,prop.MP_EMISSIVE_COLOR)
            assert edit.connect_material_expressions(surface,"",glow,"A")
        mat.set_editor_property("two_sided",True)
        edit.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    return mat


if ginkgo and "-FixturesOnly" in u.SystemLibrary.get_command_line():
    finish,water=(u.load_asset(folder+"/"+key) for key in ("M_Ginkgo","M_Watercourse"))
    assert finish and water
elif ginkgo:
    street=runpy.run_path(str(root/"Tools/StationCity/GinkgoShader.py"))
    finish,water=street["build"](assets,lib,folder,source)
elif "-FixturesOnly" in u.SystemLibrary.get_command_line():
    finish=u.load_asset(folder+"/M_District")
    assert finish
else:
    finish=shader("M_District",color,response,True)
    shader("M_SatinHull",skin,skin_response)
    detail=shader("M_SatinDetail",skin,skin_response)
    runpy.run_path(str(root/"Tools/CreateStationDetailMaterial.py"))["add_collapse"](detail)
    shader("M_DeckComposite",floor_color,"return float3(.595,.145,.10);")
basins={}
if ginkgo:
    sheets=("TidalSheet","StillSheet","Spill")
    missing_water=any((source/("SM_Ginkgo"+key+".fbx")).exists() and
                      not lib.does_asset_exist(folder+"/M_"+key) for key in sheets)
    if missing_water or "-TideportWater" in u.SystemLibrary.get_command_line():
        basins=runpy.run_path(str(root/"Tools/StationCity/GinkgoShader.py"))["build"](assets,lib,folder,source,True)
    else:
        for key in sheets:
            if (source/("SM_Ginkgo"+key+".fbx")).exists() and lib.does_asset_exist(folder+"/M_"+key):
                basins[key]=u.load_asset(folder+"/M_"+key)
u.SystemLibrary.execute_console_command(None,"Interchange.FeatureFlags.Import.FBX 0")
selected=u.SystemLibrary.get_command_line().split("-BlockSet=")
patterns=selected[-1].split()[0].split(",") if len(selected)>1 else [""]
files=[p for p in sorted(source.glob("SM_*.fbx")) if any(p.stem[3:].startswith(k) for k in patterns)]
# The extension has its own terrazzo mapping and a separate transmitting leaf
# shader. Re-importing a single fixture must keep its material assignments.
foliage=set("Citrus Magnolia Marigolds Hydrangeas TreeFern Garland WaterIris".split())
ornaments=set("Marigolds Hydrangeas TreeFern Garland WaterIris Fanlight Colonnade Arbor HullFit KeelDock".split())
halls=set("TeaHouse SkyPods FruitLoft Fanlight FruitCourt PlatformWing Orangery Kilns Liner KeelDock HullFit Bazaar Arbor Colonnade".split())
if ginkgo and any(p.stem.removeprefix("SM_Ginkgo") in foliage|halls for p in files):
    if "-GardenSurfaces" in u.SystemLibrary.get_command_line() or not all(
            lib.does_asset_exist(folder+"/"+name) for name in ("M_Tideport","M_TideportLeaves")):
        hall,leaf=runpy.run_path(str(root/"Tools/StationCity/GinkgoShader.py"))["build"](assets,lib,folder,source,tideport=True)
    else:
        hall,leaf=(u.load_asset(folder+"/"+name) for name in ("M_Tideport","M_TideportLeaves"))
    assert hall and leaf
for p in files:
    opts=u.FbxImportUI()
    opts.import_materials=False
    opts.import_textures=False
    opts.import_as_skeletal=False
    opts.static_mesh_import_data.auto_generate_collision=False
    if ginkgo:opts.static_mesh_import_data.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    opts.static_mesh_import_data.vertex_color_import_option=u.VertexColorImportOption.REPLACE
    opts.static_mesh_import_data.generate_lightmap_u_vs=False
    task=u.AssetImportTask()
    task.automated=True
    task.replace_existing=True
    task.save=not ginkgo  # Ginkgo is saved once below, after LOD setup.
    task.filename=str(p)
    task.destination_path=folder
    task.options=opts
    assets.import_asset_tasks([task])
    asset=u.load_asset(folder+"/"+p.stem)
    assert asset,p
    basin=p.stem.removeprefix("SM_Ginkgo")
    if basin in ("TidalSheet","StillSheet","Spill"):
        assert basins.get(basin),"Run ImportArt with -Ginkgo -TideportWater first"
    surface=water if p.stem=="SM_GinkgoCanal" else basins.get(basin,finish)
    if ginkgo and basin in foliage:surface=leaf
    if ginkgo and basin in halls:surface=hall
    asset.set_material(0,surface)
    levels=[]
    lods=[(1.,1.),(.49,.265),(.14,.112)]
    if ginkgo:
        if basin in basins:lods=[(1.,1.)]
        if p.stem.endswith(("Tree","Crown","Citrus","Magnolia")):lods=[(1.,1.),(.51,.69),(.222,.389),(.108,.192)]
        if basin in foliage:lods=[(1.,1.),(.68,.29),(.36,.137),(.15,.061)]
        if basin in ("KeelDock","HullFit","Liner"):lods=[(1.,1.),(.7,.58),(.32,.245)]
        if p.stem.endswith(("Home","Library","Kitchen","Hall","Nursery","Clinic","Lounge")):lods=[(1.,1.),(.43,.85),(.156,.48),(.045,.318)]
        if p.stem.endswith(("Balcony","Laundry","Flowers")):lods=[(1.,1.),(.51,.511),(.19,.253)]
    for fraction,screen in lods:
        level=u.StaticMeshReductionSettings()
        level.percent_triangles=fraction
        level.screen_size=screen
        levels.append(level)
    options=u.StaticMeshReductionOptions()
    options.reduction_settings=levels
    options.auto_compute_lod_screen_size=False
    assert meshes.set_lods(asset,options)>=0
    if ginkgo and basin in ("FruitLoft","Orangery"):
        # Foot traces and body sweeps must agree on the continuous UCX pitch line.
        asset.get_editor_property("body_setup").set_editor_property(
            "collision_trace_flag",u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    # Moving skins share collision with the train/ship. Glazing and water never obstruct sight traces.
    decorative=ginkgo and (basin in basins or basin in ornaments or basin in ("Canal","Crossline","Liner","Tender"))
    if not decorative and (not p.stem.startswith(("SM_Lining","SM_Drive")) or p.stem.endswith("Base")):
        assert meshes.get_convex_collision_count(asset)>0,p.stem
    assert lib.save_loaded_asset(asset,False)
if any("Drive".startswith(k) for k in patterns):
    for p in sorted(source.glob("S_Drive*.wav")):
        task=u.AssetImportTask()
        task.automated=True
        task.replace_existing=True
        task.save=True
        task.filename=str(p)
        task.destination_path=folder
        assets.import_asset_tasks([task])
        clip=u.load_asset(folder+"/"+p.stem)
        assert isinstance(clip,u.SoundWave),p
        clip.set_editor_property("looping",p.stem!="S_DriveRelease")
        assert lib.save_loaded_asset(clip,False)
print("MERIDIAN_BLOCKS_COMPLETE",len(files))
