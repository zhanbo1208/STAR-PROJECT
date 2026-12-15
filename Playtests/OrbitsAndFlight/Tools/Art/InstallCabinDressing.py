"""Service compartment finishes, installed retaining the live display atlas and all original slots."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
import FieldworkMaterials as graph
from FieldworkMaterials import *
dst='/Game/Survey/CrewCabin/Finishes'
def image(suffix,coord,typ,x,y):
    path=dst+'/T_'+suffix
    tex=asset(path)
    assert tex.get_editor_property('srgb')==(typ==T.SAMPLERTYPE_COLOR),path
    return sample(path,coord,typ,x,y)
def mark():
    return (node(u.MaterialExpressionVertexColor,-1490,595),'A')
def q(name,v,y):
    return node(u.MaterialExpressionScalarParameter,-641,y,parameter_name=name,default_value=v)
def pigment(name,v,y):
    return node(u.MaterialExpressionVectorParameter,-653,y,parameter_name=name,default_value=u.LinearColor(*v,1.))
def bind(mat,slot,values):
    obj=asset(dst+'/MI_M_'+slot)
    E.set_material_instance_parent(obj,mat)
    E.clear_all_material_instance_parameters(obj)
    for key,value in values.items():
        if type(value) is tuple:
            E.set_material_instance_vector_parameter_value(obj,key,u.LinearColor(*value,1.))
            got=E.get_material_instance_vector_parameter_value(obj,key)
            assert max(abs(getattr(got,k)-v) for k,v in zip('rgb',value))<1e-5
        else:
            E.set_material_instance_scalar_parameter_value(obj,key,value)
            assert abs(E.get_material_instance_scalar_parameter_value(obj,key)-value)<1.e-5
    E.update_material_instance(obj)
    assert obj.get_editor_property("parent")==mat
    assert L.save_loaded_asset(obj,False)
    u.log('Fieldwork cabin finish '+slot+' '+str(values))

def refresh(name,patches=None):
    # In a loaded ship the parent graph can have rooted objects. Update its
    # authored nodes without removing any live material inputs.
    if not L.does_asset_exist(folder+'/'+name):return None
    graph.mat=mat=asset(folder+'/'+name)
    if patches:
        seen=set()
        def update(n):
            if n is None or n in seen:return
            seen.add(n)
            if isinstance(n,u.MaterialExpressionCustom):
                text=n.get_editor_property('code').strip()
                for starts,code in list(patches.items()):
                    if text.startswith(starts):
                        n.set_editor_property('code',code)
                        del patches[starts]
                        break
            for upstream in E.get_inputs_for_material_expression(mat,n):update(upstream)
        for pin in (P.MP_BASE_COLOR,P.MP_NORMAL,P.MP_ROUGHNESS):
            update(E.get_material_property_input_node(mat,pin))
        assert not patches,(name,patches)
        finish()
    return mat

def enamel():
    # The existing deck liner is fitted to the pressed alloy sidewalls.
    # Use the same subtle orange-peel for the other enamelled castings.
    liner=asset(dst+"/M_Deck_Liner")
    graph.mat=liner
    colour=E.get_material_property_input_node(liner,P.MP_BASE_COLOR)
    relief=E.get_material_property_input_node(liner,P.MP_NORMAL)
    if isinstance(colour,u.MaterialExpressionTextureSample):
        colour.set_editor_property("texture",asset(dst+'/T_EnamelGrain'))
        colour.set_editor_property("sampler_type",T.SAMPLERTYPE_LINEAR_COLOR)
        tint=custom("return Grain*float3(.464,.402,.326);",dict(Grain=(colour,'RGB')),3,-90,-287)
        prop(tint,'BASE_COLOR')
    else:
        assert isinstance(colour,u.MaterialExpressionCustom)
    assert isinstance(relief,u.MaterialExpressionTextureSample)
    relief.set_editor_property("texture",asset(dst+'/T_EnamelNormal'))
    for name,value in (("ROUGHNESS",.594),("METALLIC",0.)):
        ctrl=E.get_material_property_input_node(liner,getattr(P,'MP_'+name))
        assert isinstance(ctrl,u.MaterialExpressionConstant)
        ctrl.set_editor_property('r',value)
    finish()
    mat=refresh("M_PressedEnamel")
    if mat is None:
        mat=start("M_PressedEnamel",False)
        uv=coordinates()
        grain=image("EnamelGrain",uv,T.SAMPLERTYPE_LINEAR_COLOR,-933,-490)
        normal=image("EnamelNormal",uv,T.SAMPLERTYPE_NORMAL,-910,320)
        colour=pigment("Pigment",(.232,.201,.163),-165)
        roll=q('Roughness',.594,148)
        prop(custom("return Pigment*(.89+.22*Grain);",dict(Pigment=(colour,"RGB"),Grain=(grain,"RGB")),3,-350,-461),"BASE_COLOR")
        prop(custom("return Base+.52*(Grain-.50);",dict(Base=roll,Grain=(grain,"G")),1,-340,53),"ROUGHNESS")
        prop(custom("return normalize(float3(N.xy*.55,N.z));",dict(N=(normal,"RGB")),3,-350,353),"NORMAL")
        scalar(0.,"METALLIC")
        scalar(.435,"SPECULAR",840)
        finish()
    for slot,col,rough in (("Cabin_Enamel",(.394,.393,.351),.444),("Cabin_ServiceEnamel",(.512,.475,.383),.482),
                            ("Cabin_Structure",(.070,.077,.077),.568)):
        bind(mat,slot,dict(Pigment=col,Roughness=rough))

def upholstery():
    repeat='return U*(Grade<.27?1.94:1.31);'
    relief="return normalize(float3(N.xy*.365,N.z));"
    mat=refresh("M_TailoredTwill",{"return U*":repeat,"return normalize(":relief})
    if mat is None:
        mat=start("M_TailoredTwill",False)
        local=coordinates(-1640,-250)
        tag=mark()
        uv=custom(repeat,dict(U=local,Grade=tag),2,-1294,-280)
        grain=image("AramidGrain",uv,T.SAMPLERTYPE_LINEAR_COLOR,-988,-433)
        normal=image("AramidNormal",uv,T.SAMPLERTYPE_NORMAL,-988,42)
        dye=pigment("Pigment",(.059,.105,.133),-673)
        nap=custom("""
        float3 base=Grade<.285?float3(.039,.057,.059):Grade>.50&&Grade<.8?Blue*.755:Blue;
        return base*lerp(.67,1.33,saturate(Grain));
        """,dict(Blue=(dye,"RGB"),Grade=tag,Grain=(grain,'G')),3,-362,-324)
        prop(nap,"BASE_COLOR")
        prop(custom(relief,dict(N=(normal,'RGB')),3,-378,53),"NORMAL")
        prop(custom("return .838-.16*(Weft-.5);",dict(Weft=(grain,'G')),1,-346,381),"ROUGHNESS")
        scalar(0.,"METALLIC")
        scalar(.265,"SPECULAR",830)
        finish()
    bind(mat,'Seat_Fabric',dict(Pigment=(.074,.107,.098)))


def canvas():
    repeat="return U*1.05;"
    dye="""
    float3 dye=Cut<.28?float3(.057,.095,.077):Cut<.625?float3(.096,.121,.081):float3(.173,.098,.037);
    if(Inner>.5) dye=Cut<.27?float3(.316,.238,.133):float3(.264,.213,.14);
    float grain=clamp(dot(C,float3(1.9,4.8,.85)),.53,1.58);
    return dye*(.23+.77*grain);
    """
    mat=refresh("M_WaxedCanvas",{"return U*":repeat,"float3 dye=":dye})
    if mat is None:
        mat=start("M_WaxedCanvas",False)
        tag=mark()
        local=coordinates(-1690,-146)
        uv=custom(repeat,dict(U=local),2,-1412,-317)
        weave=image("RefitCanvas",uv,T.SAMPLERTYPE_COLOR,-1097,-543)
        normal=image("RefitCanvasNormal",uv,T.SAMPLERTYPE_NORMAL,-1097,38)
        rough=image("RefitCanvasRough",uv,T.SAMPLERTYPE_LINEAR_COLOR,-1097,370)
        lining=q('Lining',0.,-812)
        col=custom(dye,dict(Inner=lining,Cut=tag,C=(weave,'RGB')),3,-367,-408)
        prop(col,'BASE_COLOR')
        prop(custom("return normalize(float3(N.xy*(Inner>.5?.40:.65),N.z));",dict(N=(normal,'RGB'),Inner=lining),3,-390,57),'NORMAL')
        prop(custom("return .31+.58*R;",dict(R=(rough,'R')),1,-379,434),'ROUGHNESS')
        scalar(0.,"METALLIC")
        scalar(.29,"SPECULAR",830)
        finish()
    bind(mat,'FieldBag_Canvas',dict(Lining=0.))
    bind(mat,'Cabin_Quilting',dict(Lining=1.))

def deck():
    # Each walking face stores metres from the same frame as the boarded
    # route, so the wear continues across removable plates and the seam.
    mat=refresh("M_ServiceTread")
    if mat is None:
        mat=start("M_ServiceTread",False)
        local=coordinates(-1980,-552)
        tag=mark()
        pin=q("Aisle",0.,-893)
        coord=custom("return Key<.6?P*1.64:P;",dict(P=local,Key=tag),2,-1516,-108)
        tile=image('RefitTread',coord,T.SAMPLERTYPE_COLOR,-1228,-523)
        rough=image('RefitTreadRough',coord,T.SAMPLERTYPE_LINEAR_COLOR,-1228,-60)
        relief=image('RefitTreadNormal',coord,T.SAMPLERTYPE_NORMAL,-1228,282)
        use=custom("""
        // Two lanes follow boot centres rather than the geometric centre of
        // the capsule. Scuffs fan out at the turn in from the sill.
        float x=UV.x, y=UV.y;
        float n=clamp((Thread-.04)*8.,-.17,.29);
        float along=abs(abs(y-lerp(.6,.659,saturate((x-.875)/1.76)))-.101);
        float aft=smoothstep(.716,.966,x)*(1.-smoothstep(3.185,3.82,x));
        float approach=(1.-smoothstep(.026,.130,abs(abs(x-.875)-.103))) *smoothstep(.535,.738,y);
        float bend=1.-smoothstep(.085,.29,length(UV-float2(.963,.69)));
        float use=max((1.-smoothstep(.017,.141,along))*aft,max(approach,bend));
        float dust=(.55*approach+.36*bend+.205*aft*exp(-1.8*abs(x-1.13))*use);
        if(Key>.60) return float2(0,0);
        return saturate(float2(use*(.57+.153*sin(x*17.+y*7.)+.22*n),dust*(.714+2.*n)));
        """,dict(UV=local,Thread=(tile,'G'),Key=tag),2,-835,-412)
        col=custom("""
        float3 dry=Base*lerp(float3(1.72,1.80,2.08),float3(.76,.925,1.24),Runner);
        float3 worn=dry*(1.+.43*Use.x);
        return lerp(worn,float3(.214,.142,.071),.39*Use.y);
        """,dict(Base=(tile,'RGB'),Use=use,Runner=pin),3,-344,-550)
        prop(col,"BASE_COLOR")
        prop(custom("return normalize(float3(N.xy*(.92-.54*Use.x),N.z));",dict(N=(relief,'RGB'),Use=use),3,-333,248),"NORMAL")
        prop(custom("return clamp(R+.047-.249*Use.x+.12*Use.y,.365,.914);",dict(R=(rough,'R'),Use=use),1,-335,-92),"ROUGHNESS")
        scalar(0.,"METALLIC")
        scalar(.412,"SPECULAR",865)
        finish()
    bind(mat,"Cabin_DeckTread",dict(Aisle=1.))
    bind(mat,"Cabin_FloorPlate",dict(Aisle=0.))

def instruments():
    # A bonded anti-reflective lens over the original real-time atlas.
    # Preserve the light-level and atlas inputs of both physical panel types.
    mat=asset(dst+'/M_DeckDisplay')
    graph.mat=mat
    mat.set_editor_property("has_pixel_animation",True)
    mat.set_editor_property("shading_model",u.MaterialShadingModel.MSM_DEFAULT_LIT)
    driver=E.get_material_property_input_node(mat,P.MP_EMISSIVE_COLOR)
    if isinstance(driver,u.MaterialExpressionMultiply):
        emit=custom("""
        float hi=max(max(Signal.r,Signal.g),Signal.b);
        float knee=max(0.,hi-1.05);
        return Signal*(1.-.28*knee/(.60+knee));
        """,dict(Signal=driver),3,30,-410)
        prop(emit,'EMISSIVE_COLOR')
    else:
        assert isinstance(driver,u.MaterialExpressionCustom)
    # Retain existing rooted atlas nodes and their MID parameter connections.
    colour=E.get_material_property_input_node(mat,P.MP_BASE_COLOR)
    if not colour:
        colour=node(u.MaterialExpressionConstant3Vector,-355,-163)
        prop(colour,'BASE_COLOR')
    assert isinstance(colour,u.MaterialExpressionConstant3Vector)
    colour.set_editor_property("constant",u.LinearColor(.0018,.0029,.0035,1.))
    for name,v,y in (("ROUGHNESS",.308,700),("SPECULAR",.076,840),("METALLIC",.0,970)):
        control=E.get_material_property_input_node(mat,getattr(P,'MP_'+name))
        if not control:scalar(v,name,y)
        else:
            assert isinstance(control,u.MaterialExpressionConstant)
            control.set_editor_property('r',v)
    finish()
    # Original registered face contains the label inlays. Keep that UV and
    # texture pair, but isolate the dielectric face from the metal edging.
    face=asset(dst+'/M_Deck_FrontFinish')
    for name,target in (('ROUGHNESS',.602),('METALLIC',0.)):
        value=E.get_material_property_input_node(face,getattr(P,'MP_'+name))
        assert isinstance(value,u.MaterialExpressionConstant)
        value.set_editor_property('r',target)
    E.recompile_material(face)
    assert L.save_loaded_asset(face,False)
    for key,hue,rough,metal,grain in (
        ("Graphite",(.042,.048,.048),.542,0.,.21),
        ("Key",(.117,.127,.117),.403,0.,.116),
        ("Burnished",(.405,.251,.125),.379,.84,.236)):
        obj=asset(dst+'/MI_M_Deck_'+key)
        E.set_material_instance_vector_parameter_value(obj,'Pigment',u.LinearColor(*hue,1.))
        for k,v in (('Metalness',metal),('Roughness',rough),('GrainStrength',grain)):
            E.set_material_instance_scalar_parameter_value(obj,k,v)
            assert abs(E.get_material_instance_scalar_parameter_value(obj,k)-v)<1.e-5
        E.update_material_instance(obj)
        assert L.save_loaded_asset(obj,False)
    u.log("Fieldwork installed anti-reflective dial and display glass")

def install():
    instruments()
    enamel()
    upholstery()
    canvas()
    deck()

if __name__=="__main__":install()
