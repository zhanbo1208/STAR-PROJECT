"""Axial checks on the installed crew airframe, Blender frame in metres."""
from pathlib import Path
from collections import Counter
import sys,json,math
import bpy
from mathutils import Vector

out=Path(sys.argv[-1])
obj=bpy.data.objects['CrewFuselage']
def scan(origin,direction):
    hit,p,n,i=obj.ray_cast(Vector(origin),Vector(direction))
    assert hit,(origin,direction)
    return p,n,obj.data.materials[obj.data.polygons[i].material_index].name
result={}
for side,label in ((1,'port'),(-1,'starboard')):
    casts=[]
    for r in (0.,.022,.045,.057,.067,.075,.105,.18,.225,.278,.33,.363):
        sides=48 if r else 1
        for j in range(sides):
            a=2*math.pi*j/sides
            p,n,mat=scan((-8.8,side*.782+1.30*r*math.cos(a),.67+1.50*r*math.sin(a)),(1,0,0))
            casts.append((r,p.x,n.x,mat))
    painted=[item for item in casts if item[3] in ('M_Hull_Paint','M_Registered_Survey_Skin','M_Cabin_Enamel')]
    result[label]=dict(axial_first=casts[0][3],axial_first_m=round(casts[0][1],6),
        inset_from_exit_mm=round((casts[0][1]+7.406)*1000,2),rays=len(casts),white_paint=len(painted),
        surfaces=dict(Counter(c[-1] for c in casts)))
    print(label,result[label])
    if out.parent.name=='After':
        assert not painted and result[label]['inset_from_exit_mm']>540
# Diagnostic exposure for a view from under the same wing. The first
# downward hit should be ground equipment or empty space, never a back face.
for z,label in ((1.502,'handrail'),(.978,'railside')):
    found=[]
    for d in (-1,1):
        h,p,n,f=obj.ray_cast(Vector((-.98,-3.882,z)),Vector((0,0,d)))
        if h:
            found.append([d,round(p.z,5),round(n.z,5),obj.data.materials[obj.data.polygons[f].material_index].name])
    inside=any(a[0]*a[2]>.5 for a in found)
    result[label]=dict(inside=inside,hits=found,z_m=z)
    if label=='railside':assert not inside
out.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
