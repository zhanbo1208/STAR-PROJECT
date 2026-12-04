"""Build a portable .blend with the exact freight meshes and their packed PBR sheets.

blender -b --python Tools/FreightBlenderLibrary.py -- /absolute/path/Meridian-Freight.blend
"""
from pathlib import Path
import sys
import bpy
from mathutils import Vector

source=Path(__file__).resolve().parents[1]/"ArtSource/Freight"
destination=Path(sys.argv[sys.argv.index("--")+1]).resolve()
destination.parent.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
material=bpy.data.materials.new("Meridian | field coatings")
material.use_nodes=True
tree=material.node_tree
bsdf=tree.nodes.get("Principled BSDF")
def sheet(kind, y):
    image=bpy.data.images.load(str(source/f"T_Freight_{kind}.png"),check_existing=True)
    if kind!="Color":
        image.colorspace_settings.name="Non-Color"
    if kind=="Masks":
        image.alpha_mode="CHANNEL_PACKED"
    image.pack()
    node=tree.nodes.new("ShaderNodeTexImage")
    node.image=image
    node.location=(-760,y)
    return node

color, normal, masks = sheet("Color",260), sheet("Normal",-40), sheet("Masks",-320)
trim=tree.nodes.new("ShaderNodeUVMap")
trim.uv_map="FreightFinish"
for sample in (color,normal,masks):tree.links.new(trim.outputs["UV"],sample.inputs["Vector"])
detail=sheet("Detail",-630)
metric=tree.nodes.new("ShaderNodeUVMap")
metric.uv_map="SurfaceMetres"
tree.links.new(metric.outputs["UV"],detail.inputs["Vector"])
def math_node(op,a,b):
    node=tree.nodes.new("ShaderNodeMath")
    node.operation=op
    for socket,value in zip(node.inputs,(a,b)):
        if isinstance(value,(int,float)):socket.default_value=value
        else:tree.links.new(value,socket)
    return node.outputs[0]
grain=math_node("SUBTRACT",detail.outputs["Color"],.5)
scale=math_node("ADD",math_node("MULTIPLY",grain,.63),1.)
paint=tree.nodes.new("ShaderNodeMixRGB")
paint.blend_type="MULTIPLY"
paint.inputs[0].default_value=1.
tree.links.new(color.outputs["Color"],paint.inputs[1])
tree.links.new(scale,paint.inputs[2])
tree.links.new(paint.outputs[0],bsdf.inputs["Base Color"])
tree.links.new(color.outputs["Color"],bsdf.inputs["Emission Color"])
tree.links.new(masks.outputs["Alpha"],bsdf.inputs["Emission Strength"])
channels=tree.nodes.new("ShaderNodeSeparateColor")
channels.location=(-390,-300)
tree.links.new(masks.outputs["Color"],channels.inputs["Color"])
tree.links.new(math_node("ADD",channels.outputs["Green"],math_node("MULTIPLY",grain,.28)),bsdf.inputs["Roughness"])
tree.links.new(channels.outputs["Blue"],bsdf.inputs["Metallic"])
bump=tree.nodes.new("ShaderNodeNormalMap")
bump.location=(-390,-70)
axes=tree.nodes.new("ShaderNodeSeparateColor")
tree.links.new(normal.outputs["Color"],axes.inputs["Color"])
tangent=tree.nodes.new("ShaderNodeCombineColor")
tree.links.new(axes.outputs["Red"],tangent.inputs["Red"])
tree.links.new(math_node("SUBTRACT",1.,axes.outputs["Green"]),tangent.inputs["Green"])
tree.links.new(axes.outputs["Blue"],tangent.inputs["Blue"])
tree.links.new(tangent.outputs["Color"],bump.inputs["Color"])
tree.links.new(bump.outputs["Normal"],bsdf.inputs["Normal"])

placements={
    "FieldCabin":(0,0), "ServicePod":(1,12), "ISOBox":(1,-14), "Manifold":(15,0),
    "GrateRun":(-12,11), "BerthPanels":(-45,0), "ServiceRoad":(-48,27), "ApronPlates":(-27,27), "OpsPylon":(-3,8),
    "Drill":(17,15), "Silo":(29,15), "Belt":(25,-12), "Gantry":(29,41),
    "RefineryGate":(111,18), "TransferHall":(117,138)}
for name,(x,y) in placements.items():
    result=bpy.ops.import_scene.fbx(filepath=str(source/f"SM_{name}.fbx"),use_anim=False)
    assert result=={"FINISHED"},name
    meshes=[o for o in bpy.context.selected_objects if o.type=="MESH"]
    assert len(meshes)==1,name
    item=meshes[0]
    item.name="SM_"+name
    assert item.data.uv_layers.get("FreightFinish") and item.data.uv_layers.get("SurfaceMetres"),name
    for slot in item.material_slots:
        assert slot.material and slot.material.name.split(".")[0]=="FreightFinish",name
        slot.material=material
    item.location+=Vector((x,y,0))
    item.asset_mark()
    item.asset_data.description="Meridian site kit | "+name
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=="VIEW_3D":
            view=area.spaces.active
            view.region_3d.view_location=(-2,0,3)
            view.region_3d.view_rotation=Vector((17,20,-9)).to_track_quat("-Z","Y")
            view.region_3d.view_distance=23.5
            view.clip_end=3000
            view.shading.type="MATERIAL"
            view.overlay.show_overlays=False
bpy.context.scene.unit_settings.system="METRIC"
bpy.ops.object.select_all(action="DESELECT")
bpy.context.view_layer.objects.active=bpy.data.objects["SM_FieldCabin"]
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(destination),compress=True)
print("FREIGHT_LIBRARY",len(placements),"meshes",sum(bool(i.packed_file) for i in bpy.data.images),"packed images")
