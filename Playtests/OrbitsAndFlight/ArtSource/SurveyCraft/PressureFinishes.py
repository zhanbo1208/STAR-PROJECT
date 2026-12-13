"""Blender preview of the registered Unreal paint layers. File normals are DirectX."""
from pathlib import Path
import bpy

MAPS=Path(__file__).resolve().parents[1]/'Fieldwork/Maps'

def bind(material,prefix):
    if not (MAPS/'LaunchMaps.json').is_file():
        return False
    tree=material.node_tree
    tree.nodes.clear()
    def add(label,x,y):
        n=tree.nodes.new(label);n.location=x,y
        return n
    def connect(node,output,dest,input):
        tree.links.new(node.outputs[output],dest.inputs[input])
    def texture(suffix,y):
        node=add('ShaderNodeTexImage',-1080,y)
        node.image=bpy.data.images.load(str(MAPS/('T_FS_'+prefix+suffix+'.png')),check_existing=True)
        node.image.colorspace_settings.name='sRGB' if suffix=='Color' else 'Non-Color'
        node.extension='EXTEND'
        return node
    bs=add('ShaderNodeBsdfPrincipled',-65,360)
    output=add('ShaderNodeOutputMaterial',293,360)
    connect(bs,0,output,0)
    connect(texture('Color',510),'Color',bs,'Base Color')
    orm=add('ShaderNodeSeparateColor',-696,136)
    connect(texture('ORM',163),'Color',orm,'Color')
    connect(orm,'Green',bs,'Roughness')
    connect(orm,'Blue',bs,'Metallic')
    # The red channel is contact occlusion for indirect lighting in Unreal.
    raw=add('ShaderNodeSeparateColor',-722,-219)
    connect(texture('Normal',-214),'Color',raw,'Color')
    flip=add('ShaderNodeMath',-540,-292)
    flip.operation='SUBTRACT'
    flip.inputs[0].default_value=1.
    connect(raw,1,flip,1)
    packed=add('ShaderNodeCombineColor',-361,-215)
    connect(raw,0,packed,0)
    connect(flip,0,packed,1)
    connect(raw,2,packed,2)
    bump=add('ShaderNodeNormalMap',-188,-211)
    connect(packed,0,bump,'Color')
    connect(bump,0,bs,'Normal')
    return True

def refresh():
    bpy.context.preferences.filepaths.save_version=0
    for name,key in [('M_Registered_Survey_Skin','Hull'),('M_LaunchWingSkin','Wing')]:
        assert bind(bpy.data.materials[name],key)
    bpy.ops.wm.save_as_mainfile(filepath=bpy.data.filepath,compress=True)

if __name__=='__main__':refresh()
