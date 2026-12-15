"""Install Field Service finishes with full UE editor Python after the base family imports."""
from pathlib import Path
import os,sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
import unreal as u

root=Path(__file__).resolve().parents[2]
maps=root/'Build/ArtReview/Maps'
dst='/Game/Survey/CrewCabin/Finishes'
crew='/Game/Survey/Crew'
E=u.MaterialEditingLibrary
L=u.EditorAssetLibrary
A=u.AssetToolsHelpers.get_asset_tools()
P=u.MaterialProperty
S=u.MaterialSamplerType
C=u.TextureCompressionSettings

def load(path):
    obj=u.load_asset(path)
    if not obj: raise FileNotFoundError(path)
    return obj

def textures(only_skins=False):
    tasks=[]
    sources={k.name:k for k in maps.glob('T_FS_*.png')}
    registered=root/'ArtSource/Fieldwork/Maps'
    if (registered/'LaunchMaps.json').is_file():
        sources.update({f.name:f for f in registered.glob('T_FS_*.png')})
    for file in sorted(sources.values()):
        if only_skins and not file.stem.startswith(('T_FS_Hull','T_FS_Wing')):continue
        task=u.AssetImportTask()
        task.filename=str(file)
        task.destination_name=file.stem
        task.destination_path=(crew+'/Finishes' if file.stem.startswith(('T_FS_Twill','T_FS_Webbing')) else dst)
        task.save=False
        task.automated=True
        task.replace_existing=True
        tasks.append(task)
    assert len(tasks)==(6 if only_skins else 10)
    A.import_asset_tasks(tasks)
    result={}
    for task in tasks:
        name=task.destination_name
        t=load(task.destination_path+'/'+name)
        t.set_editor_property('srgb',name.endswith('Color'))
        t.set_editor_property('compression_settings',C.TC_NORMALMAP if name.endswith('Normal') else C.TC_MASKS if name.endswith('ORM') else C.TC_DEFAULT)
        if name.startswith(('T_FS_Hull','T_FS_Wing')):
            t.set_editor_property('address_x',u.TextureAddress.TA_CLAMP)
            t.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
        assert L.save_loaded_asset(t,False)
        result[name[5:]]=t
    return result

def skin(name,prefix,assets):
    m=load(dst+'/'+name)
    for i,(channel,sampler,bindings) in enumerate((
            ('Color',S.SAMPLERTYPE_COLOR,[('RGB',P.MP_BASE_COLOR)]),
            ('Normal',S.SAMPLERTYPE_NORMAL,[('RGB',P.MP_NORMAL)]),
            ('ORM',S.SAMPLERTYPE_MASKS,[('R',P.MP_AMBIENT_OCCLUSION),('G',P.MP_ROUGHNESS),('B',P.MP_METALLIC)]))):
        # Retain the authored graph. UE keeps references to loaded expressions during startup.
        n=E.get_material_property_input_node(m,bindings[0][1])
        if not isinstance(n,u.MaterialExpressionTextureSample):
            n=E.create_material_expression(m,u.MaterialExpressionTextureSample,-530,i*295-245)
        n.set_editor_property('texture',assets[prefix+channel])
        n.set_editor_property('sampler_type',sampler)
        for component,prop in bindings:
            assert E.connect_material_property(n,component,prop)
    E.recompile_material(m)
    assert L.save_loaded_asset(m,False)

def change(path,scalars=None,vectors=None,images=None):
    m=load(path)
    for group,kind in ((scalars,'scalar'),(vectors,'vector'),(images,'texture')):
        for key,value in (group or {}).items():
            if kind=='vector':value=u.LinearColor(*value,1.)
            getattr(E,'set_material_instance_'+kind+'_parameter_value')(m,key,value)
            actual=getattr(E,'get_material_instance_'+kind+'_parameter_value')(m,key)
            if kind=='scalar': good=abs(value-actual)<1.e-5
            elif kind=='vector': good=max(abs(getattr(actual,k)-getattr(value,k)) for k in 'rgb')<1.e-5
            else: good=actual==value
            if not good: raise RuntimeError(f'{path} {key}: {actual} vs {value}')
    E.update_material_instance(m)
    assert L.save_loaded_asset(m,False)

def wing(assets):
    # The base layers are mirrored in the original registered UVs. Supply
    # handedness from the four linear alpha codes authored on the panels.
    import FieldworkMaterials as f
    f.folder=dst
    # The launch is loaded during module startup, so the original texture
    # samples can be rooted. Retain them and extend the existing graph.
    m=f.mat=load(dst+'/M_LaunchWingSkin')
    colour=E.get_material_property_input_node(m,P.MP_BASE_COLOR)
    source=(root/'Tools/SurfaceShaders/LaunchWear.ush').read_text(encoding='utf-8-sig')
    if isinstance(colour,u.MaterialExpressionCustom):
        entry=E.get_inputs_for_material_expression(m,colour)
        assert len(entry)==1 and isinstance(entry[0],u.MaterialExpressionCustom)
        assert 'Sheet' in entry[0].get_editor_property('code')
        if entry[0].get_editor_property('code')!=source:
            entry[0].set_editor_property('code',source)
            f.finish()
        u.log('Fieldwork retained registered launch wear')
        return
    pigment=colour
    orm=E.get_material_property_input_node(m,P.MP_METALLIC)
    normal=E.get_material_property_input_node(m,P.MP_NORMAL)
    for node,label in [(colour,'WingColor'),(orm,'WingORM'),(normal,'WingNormal')]:
        assert isinstance(node,u.MaterialExpressionTextureSample),node
        node.set_editor_property('texture',assets[label])
    uv=f.coordinates(-1654,-329)
    vc=f.node(u.MaterialExpressionVertexColor,-1130,47)
    wear=f.custom(source,
                  {'Pigment':(pigment,'RGB'),'Orm':(orm,'RGB'),'Sheet':(vc,'A'),'UV':uv},4,-688,-567)
    f.prop(f.custom("return W.rgb;",dict(W=wear),3,-255,-662),'BASE_COLOR')
    f.prop(f.custom("return W.a;",dict(W=wear),1,-255,-374),'ROUGHNESS')
    f.prop(orm,'AMBIENT_OCCLUSION','R')
    f.prop(orm,'METALLIC','B')
    f.prop(normal,'NORMAL','RGB')
    f.finish()

def launch():
    limited=os.environ.get('FIELDWORK_PRESSURE_SKINS')=='1'
    if os.environ.get('FIELDWORK_GRAPH_ONLY')=='1':
        wing({n:load(dst+'/T_FS_'+n) for n in ('WingColor','WingNormal','WingORM')})
        u.log('Fieldwork installed graph on the six registered maps')
        return
    assets=textures(limited)
    skin('M_Registered_Survey_Skin','Hull',assets)
    if (root/'ArtSource/Fieldwork/Maps/LaunchMaps.json').is_file():
        wing(assets)
    else:
        skin('M_LaunchWingSkin','Wing',assets)
    if limited:
        u.log('Fieldwork installed six registered skin maps and both pressure materials')
        return
    for label,pigment,roughness,metal,grain in (
        ('Hull_Paint',(.682,.649,.552),.395,0,.145),('Hull_Trim',(.082,.093,.091),.388,.02,.28),
        ('Hull_Accent',(.416,.036,.016),.35,0,.155),('Gear_Enamel',(.51,.495,.447),.452,0,.25),
        ('Metal_Bare',(.495,.508,.524),.343,1,.24),('Metal_Polished',(.654,.68,.702),.217,1,.088),
        ('Safety_Yellow',(.78,.319,.033),.39,0,.21),('Shoe_Rubber',(.023,.026,.027),.798,0,.22),
        ('Walkway_Tread',(.283,.294,.275),.459,.84,.41),('Pod_Fairing',(.61,.566,.484),.389,0,.23),
        ('Instrument_Enamel',(.447,.47,.434),.465,0,.22),('Console_Matte',(.072,.078,.077),.693,0,.16)):
        change(dst+'/MI_M_'+label,dict(Roughness=roughness,Metalness=metal,GrainStrength=grain),dict(Pigment=pigment))
    for label,pigment,roughness,style in (
        ('Fabric_SuitOuter',(.600,.576,.498),.743,'Twill'),('Fabric_Convolute',(.137,.139,.128),.81,'Webbing'),
        ('Fabric_PackCover',(.358,.304,.223),.79,'Twill'),('Fabric_FieldWeb',(.118,.115,.103),.82,'Webbing'),
        ('Fabric_Webbing',(.085,.079,.063),.817,'Webbing'),('Fabric_Worn',(.334,.322,.276),.821,'Twill'),
        ('Fabric_OxideCanvas',(.402,.046,.018),.765,'Twill'),('Cord_Shadow',(.047,.055,.053),.83,'Webbing'),
        ('Fabric_GloveShell',(.408,.396,.341),.812,'Twill'),('Hose_BraidedSleeve',(.108,.115,.094),.688,'Webbing')):
        change(crew+'/MI_'+label,dict(Roughness=roughness),dict(Pigment=pigment),
               dict(Cloth=assets[style+'Grain'],Relief=assets[style+'Normal']))
    import runpy
    runpy.run_path(str(Path(__file__).with_name("InstallCabinDressing.py")))["install"]()
    u.log('Installed pressure skins, hardware and crew suit')

if __name__=='__main__':launch()
