"""Blender 5.3. Station-local daylight visibility and contact for four walking decks.
Build after the production FBXs. Vertices are evaluated in metres before the wheel
transform. The RGB+A mask stores sun and local occlusion, never a background.
"""
from pathlib import Path
import struct
from math import cos, radians, pi
import bpy
import numpy as np
from mathutils import Matrix,Vector
from mathutils.bvhtree import BVHTree

base=Path(__file__).resolve().parents[2]/"ArtSource/OrbitalStation/City/Ginkgo"
N=1024
cache={}


def load(name):
    if name in cache:return cache[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(base/("SM_Ginkgo"+name+".fbx")),use_anim=False)
    obj=next(x for x in bpy.context.scene.objects if x.type=="MESH" and not x.name.startswith("UCX"))
    verts=[]
    for v in obj.data.vertices:
        x,y,z=obj.matrix_world@v.co
        verts.append((x,-y,z))
    faces=[tuple(p.vertices[:]) for p in obj.data.polygons]
    print(name,len(verts),np.round(np.max(verts,axis=0),2),flush=True)
    cache[name]=verts,faces
    return cache[name]


class Lightwell:
    def __init__(self,stem,dx,dy,level=0.):
        self.level=level
        self.name=stem
        self.verts=[]
        self.faces=[]
        self.axis=Vector((dx,dy,1)).normalized()
        # Identical projection and addressing in GinkgoShader.py.
        x,y=np.meshgrid((np.arange(N,dtype=np.float32)+.5)/N,(np.arange(N,dtype=np.float32)+.5)/N)
        self.x,self.y=(24*x-1,24*y-23) if stem=="L03" else (12*x-13,24*y+1)
        self.contact=np.ones_like(x)

    def item(self,key,x=0,y=0,z=0,angle=0,scale=1,ceiling=8.9):
        verts,faces=load(key)
        tx=Matrix.Translation((x,y,z))@Matrix.Rotation(radians(angle),4,'Z')@Matrix.Scale(scale,4)
        start=len(self.verts)
        pts=[tx@Vector(p) for p in verts]
        self.verts.extend(pts)
        for f in faces:
            # Skylights/linen transmit direct sunlight, mullions cast shadows.
            if self.level+.02<pts[f[0]].z<ceiling:
                self.faces.append(tuple(index+start for index in f))

    def occlude(self,d,weight=.64,falloff=.39):
        self.contact=np.minimum(self.contact,1.-weight*np.exp(-np.maximum(d,0)/falloff))

    def render(self):
        print("Tracing",self.name,len(self.faces),flush=True)
        tree=BVHTree.FromPolygons(self.verts,self.faces)
        self.verts.clear()
        self.faces.clear()
        ray=tree.ray_cast
        # Average four subpixels. A small penumbra survives at grazing angles.
        f=np.zeros_like(self.x)
        dx=self.x[0,1]-self.x[0,0]
        dy=self.y[1,0]-self.y[0,0]
        for i,j in ((-.21,-.21),(.21,.21),(.21,-.21),(-.21,.21)):
            direction=(self.axis+Vector((i*.004,j*.004,0))).normalized()
            for n in range(N):
                y=float(self.y[n,0]+dy*j)
                f[n]+=np.fromiter((ray((x,y,self.level+.018),direction,15.)[3] is None for x in self.x[n]+dx*i),
                                 dtype=np.float32,count=N)
        f=f*.25
        # Occlusion by the upper glazing bars, projected along the same ray.
        gap_to_glass=(11.78 if self.name=='L03' else 9.92)-self.level
        px=self.x+self.axis.x/self.axis.z*gap_to_glass
        py=self.y+self.axis.y/self.axis.z*gap_to_glass
        def gap(t,period,width):
            return np.clip((np.abs((t+period*.5)%period-period*.5)-width)/.087,0.,1.)
        grid=gap(py-2.51,1.3575,.037)*gap(px+9.632,1.084,.032)
        ribs=gap(py-2.51,5.43,.136)
        if self.name=="L03":
            grid=gap(py+.319*px,1.444,.046)*gap(px,2.44,.048)
            ribs=gap(py+.319*px,7.22,.145)
        f*=.16+.84*grid*ribs
        for _ in range(2):
            f=(f*5+sum(np.roll(f,d,axis=a) for d in (1,-1) for a in (0,1)))/9
        return f,self.contact


def orchard():
    a=Lightwell("L03",-.976,-.385)
    a.item("FruitCourt",ceiling=6.56)
    a.item("FruitLoft")
    a.occlude(np.hypot(np.maximum(abs(a.x-15.84)-1.,0),np.maximum(abs(a.y+15.71)-2.28,0)),.71,.363)
    for x in (3.64,18.46):
        for j in range(4):
            y=-16.47+j*4.21
            a.item("Citrus",x,y,.933,j*93.+x*17.,1.13+.142*cos(j*1.87+x))
            a.occlude(np.hypot(np.maximum(abs(a.x-x)-1.019,0),np.maximum(abs(a.y-y)-1.834,0)),.75,.344)
    a.item("Citrus",11.55,-9.97,.938,17.,1.186)
    a.occlude(np.hypot(a.x-11.55,a.y+9.97)-2.631,.84,.46)
    a.occlude(np.hypot(np.maximum(abs(a.x-6.1)-.46,0),np.maximum(abs(a.y+14.94)-1.314,0)),.76,.196)
    a.occlude(-1.968-a.y,.66,.52)
    return a.render()


def orangery():
    a=Lightwell("A",-.49,-.418)
    a.item("Orangery")
    a.item("SkyPods")
    a.occlude(np.hypot(np.maximum(abs(a.x+3.68)-.74,0),np.maximum(abs(a.y-6.82)-2.28,0)),.65,.31)
    for j in range(3):
        y=5.97+7.31*j
        a.item("Magnolia",-9.23,y,.584,72.+j*105.,1.084)
        a.item("TreeFern",-9.813,y+.716,.607,117.*j,1.083)
        a.occlude(np.hypot(a.x+9.23,a.y-y)-1.48,.83,.415)
        a.occlude(np.hypot(a.x+9.23,a.y-y)-2.03,.5,.336)
    a.occlude(np.minimum(a.x+11.12,-2.595-a.x),.66,.39)
    return a.render()


def tea():
    # Low-angle light comes through the open west wall of the tea room.
    a=Lightwell("L03",-1.54,-.524,5.95)
    a.item("FruitLoft",ceiling=9.44)
    a.item("TeaHouse",ceiling=9.44)
    for j in range(5):
        v=-16.788+j*2.45
        a.item("Marigolds",17.306,v,6.198,47*j,.55)
        a.item("Garland",17.082,v,9.108,180,.69,ceiling=9.45)
        a.occlude(np.hypot(a.x-17.306,a.y-v)-.242,.76,.26)
    a.occlude(20.642-a.x,.63,.54)
    a.occlude(a.y+19.626,.73,.376)
    for y in (-16.011,-13.567,-6.216,-3.766):
        a.occlude(np.hypot(a.x-19.501,a.y-y)-.29,.82,.259)
        a.occlude(np.hypot(a.x-18.904,a.y-y+.077)-.16,.69,.172)
    return a.render()


def dome():
    a=Lightwell("A",-.63,-.38,5.32)
    a.item("SkyPods",ceiling=9.6)
    a.item("Orangery",ceiling=9.6)
    for i in range(3):
        y=5.97+7.31*i
        a.item("TreeFern",-10.176,y,5.877,37.+73*i,.84)
        for s in (-1,1):
            a.occlude(np.hypot(a.x+8.542-1.752*s,np.maximum(abs(a.y-y)-.962,0))-.39,.79,.27)
    a.item("Magnolia",-8.542,22.315,5.917,91.,.614)
    a.item("Citrus",-8.542,4.245,5.917,108.,.609)
    return a.render()


if __name__=="__main__":
    sun0,ao0=orchard()
    sun1,ao1=orangery()
    sun2,ao2=tea()
    sun3,ao3=dome()
    with (base/"T_TideportSky.tga").open("wb") as out:
        out.write(struct.pack("<BBBHHBHHHHBB",0,0,2,0,0,0,0,0,N*2,N,32,40))
        atlas=np.concatenate([np.stack([ao0,sun1,sun0,ao1],axis=-1),np.stack([ao2,sun3,sun2,ao3],axis=-1)],axis=1)
        out.write(np.clip(atlas*255+.5,0,255).astype('uint8').tobytes())
    print("DAYLIGHT_COMPLETE",flush=True)
