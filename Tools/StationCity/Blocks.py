"""Blender source for the occupied streets, in metres. Run with --background --python."""
from pathlib import Path
import importlib.util
import math
import random
import re
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
import Workshops as works
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Vector, Matrix

tools = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("residence_models", tools / "StationLife/Model.py")
kit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(kit)
kit.out = tools.parent / "ArtSource/OrbitalStation/City/Blocks"
kit.out.mkdir(parents=True, exist_ok=True)
# Read authored eave heights straight from the same schedule as the lights.
plan = (tools.parent / "Source/StarProject/MeridianDistricts.h").read_text()
catalog = dict(re.findall(r'\{TEXT\("(\w+)"\),TEXT\("[^"]+"\),([\d.]+)\}', plan))
assert len(catalog) == 16
finishes = ("chalk fog hull basalt bronze oak cedar ink "
            "sea kelp clay saffron ice wine indigo sand "
            "window aqua glow milk screen grid linen copper "
            "fern moss leaf bark ceramic jade brass solar "
            "planks paving service garden").split()
tau = math.tau


class Block(kit.Furniture):
    def __init__(self, seed):
        super().__init__()
        self.r = random.Random(seed)
        self.metric = []
        self.paving = {}
        self.rises = {}  # Optional difference in Z from -Y to +Y for a convex ramp.

    def tile(self, uv, finish):
        n = finishes.index(finish)
        self.metric.append(uv)
        # Inverted V in FBX. UV0 indexes finishes, UV1 keeps a metre consistent
        # between a cabinet and a 40 m roof. Leave a margin for LOD reduction.
        us, vs = zip(*uv)
        return [((n % 8 + .08 + .84*(u-min(us))/max(.00001,max(us)-min(us)))/8,
                 1-(n//8 + .08 + .84*(v-min(vs))/max(.00001,max(vs)-min(vs)))/4) for u,v in uv]

    def b(self,x,y,z,w,d,h,mat,solid=False,bevel=0.,turn=0.):
        # Fine trim gets a single fold. The silhouettes and furniture get
        # actual rounded profiles, independent of the shading material.
        if bevel:
            self.box((x,y,z),(w,d,h),mat,bevel,Matrix.Rotation(turn,3,'Z') if turn else None)
        else:
            ca,sa = math.cos(turn),math.sin(turn)
            self.rings([[(x+u*ca-v*sa,y+u*sa+v*ca,z+t) for u,v in
                         ((-w/2,-d/2),(w/2,-d/2),(w/2,d/2),(-w/2,d/2))] for t in (-h/2,h/2)],mat)
        if solid:
            self.colliders.append(((x,y,z),(w,d,h)))

    def curved(self,x,y,z,w,d,h,r,mat,solid=False):
        r=min(w*.49,d*.49,r)
        path=[]
        for i,(u,v) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for j in range(6):
                a=(i+j/5)*tau/4
                path.append((x+u*(w/2-r)+r*math.cos(a),y+v*(d/2-r)+r*math.sin(a)))
        self.rings([[(a,b,z+t) for a,b in path] for t in (-h/2,h/2)],mat)
        if solid:
            self.colliders.append(((x,y,z),(w,d,h)))

    def rod(self,a,b,r,mat,n=8,r2=None):
        p,q=Vector(a),Vector(b)
        basis=(q-p).to_track_quat('Z','Y').to_matrix()
        self.rings([[c+basis@Vector((w*math.cos(i*tau/n),w*math.sin(i*tau/n),0)) for i in range(n)]
                    for c,w in ((p,r),(q,r if r2 is None else r2))],mat,True)

    def hoop(self,x,y,z,r,width,mat,tilt=0.,segments=36,start=0.,sweep=tau):
        # Continuous circular sweep with a smooth, six-sided section.
        spin=Matrix.Rotation(tilt,3,'Y')
        rings=[]
        for i in range(segments+1):
            a=start+sweep*i/segments
            out=Vector((math.cos(a),math.sin(a),0))
            rings.append([Vector((x,y,z))+spin@(out*(r+width*math.cos(j*tau/6))
                          -Vector((0,0,width*math.sin(j*tau/6)))) for j in range(6)])
        self.rings(rings,mat,True,False)

    def leaf(self,p,theta,length,width,rise,mat):
        right=Vector((-math.sin(theta),math.cos(theta),0))*width
        axis=Vector((math.cos(theta),math.sin(theta),0))*length
        root=Vector(p)
        bend=self.r.uniform(.17,.37)*length
        twist=self.r.uniform(-.56,.56)
        start=len(self.vertices)
        for t in (0,.29,.68,1.):
            mid=root+axis*t+Vector((0,0,rise*t+bend*math.sin(t*math.pi)))
            cross=(right+Vector((0,0,width*twist*t)))*(.021+math.sin(t*math.pi))
            self.vertices.extend((mid-cross,mid+cross))
        for j in range(start,start+6,2):
            self.face([j,j+2,j+3,j+1],mat,True)

    def plant(self,x,y,z,r,count=20):
        for i in range(count):
            a=self.r.uniform(0,tau)
            k=self.r.random()
            self.leaf((x,y,z),a,r*(.85-.46*k),r*self.r.uniform(.06,.15),r*(.2+1.18*k),
                      self.r.choice(("fern","leaf","moss")))

    def tree(self,x,y,h,r=1.55,full=False):
        self.cylinder(x,y,[(-.1,r*.74),(.12,r*.84),(.65,r),(.74,r),(.78,r*.95)],"ceramic",24)
        self.cylinder(x,y,[(.77,r*.91),(.794,r*.91)],"basalt",24)
        self.hoop(x,y,.62,r,.041,"brass",segments=24)
        self.colliders.append(((x,y,.35),(1.72*r,1.72*r,.86)))
        pivot=Vector((x+.27,y-.19,h*.47))
        self.rod((x,y,.72),pivot,h*.033,"bark",12,h*.018)
        for i in range(8):
            a=i*2.39
            q=Vector((math.cos(a),math.sin(a),0))
            base=pivot+q*h*.16+Vector((0,0,h*self.r.uniform(.02,.22)))
            self.rod(pivot,base,h*.015,"bark",8,h*.008)
            if i%2==0:self.plant(x+q.x*r*.63,y+q.y*r*.63,.78,r*.43,11)
            for j in range(3):
                v=a+(j-1)*1.13
                twig=base+Vector((math.cos(v),math.sin(v),self.r.uniform(.42,1.62)))*h*.13
                self.rod(base,twig,h*.012,"bark",6,.023)
                for k in range(7 if full else 4):
                    a=k*2.39+i*1.54
                    anchor=base.lerp(twig,self.r.uniform(.24,.98))
                    tip=anchor+Vector((math.cos(a),math.sin(a),self.r.uniform(-.4,.96)))*h*.089
                    self.rod(anchor,tip,.023,"bark",5,.008)
                    for l in range(9 if full else 6):
                        self.leaf(anchor.lerp(tip,self.r.uniform(.34,1.04)),self.r.uniform(0,tau),
                                  self.r.uniform(.035,.09)*h,h*self.r.uniform(.008,.019),self.r.uniform(-.073,.046)*h,
                                  self.r.choice(("fern","moss","leaf","kelp")))

    def counter(self,x,y,width,mat,work="chalk",solid=True):
        self.curved(x,y,.43,1.25,width-.14,.97,.22,mat,solid)
        self.curved(x,y,.98,1.46,width,.13,.32,work)
        self.b(x+.631,y,.69,.025,width-.68,.075,"brass")
        self.b(x+.636,y,.17,.032,width-.7,.12,"ink")

    def stool(self,x,y,mat,height=.49):
        self.cylinder(x,y,[(-.07,.18),(.045,.26),(.073,.23),(.095,.066),(height-.07,.065)],"hull",10)
        self.cylinder(x,y,[(height-.08,.26),(height,.33),(height+.04,.29)],mat,16)
        self.colliders.append(((x,y,height*.46),(.51,.51,height*1.1)))

    def console(self,x,y,z,w=1.5):
        self.b(x,y,z+.20,.12,.13,.44,"hull")
        self.b(x,y,z+.62,.16,w,.78,"ink",False,.049)
        self.b(x+.085,y,z+.62,.02,w*.91,.65,"screen")
        self.b(x+.18,y,z+.028,.29,w*.79,.052,"basalt")
        self.b(x+.19,y,z+.058,.16,w*.69,.01,"grid")

    def books(self,x,y,z,depth=1.9):
        off=-depth/2
        while off<depth/2-.20:
            size=self.r.uniform(.07,.19)
            height=self.r.uniform(.24,.47)
            self.b(x,y+off+size/2,z+height/2,.25,size-.009,height,
                   self.r.choice(("cedar","linen","sea","clay","saffron","hull","indigo")))
            off+=size

    def case(self,x,y,z,w,d,h,mat):
        self.b(x,y,z+h*.5,w,d,h,mat,False,.064)
        for t in (-.32,.32):
            self.b(x,y+t*d,z+h*.5,w+.024,.067,h+.024,"basalt")
        self.b(x+w*.5+.008,y,z+.63*h,.018,.38*d,.18*h,"sand")
        self.b(x+w*.5+.018,y,z+.63*h,.013,.23*d,.105*h,"grid")

    def floor(self,x0,x1,y0,y1,finish,base=.066,pitch=.56,extra=()):
        # Thin finishes follow the 1,948 m wheel. The actual floor retains collision.
        nx,ny=math.ceil((x1-x0)/pitch)+1,math.ceil((y1-y0)/pitch)+1
        xx,yy=np.meshgrid(np.linspace(x0,x1,nx),np.linspace(y0,y1,ny))
        distance=np.full_like(xx,6.)
        for (x,y,z),(w,d,h) in [*self.colliders,*extra]:
            if z-h*.5>.74:continue
            q=np.maximum(abs(xx-x)-w*.5,0)**2+np.maximum(abs(yy-y)-d*.5,0)**2
            distance=np.minimum(distance,q)
        occlusion=.96-.58*np.exp(-distance/.183)-.21*np.exp(-distance/2.94)
        start=len(self.vertices)
        for x,y,ao in zip(xx.flat,yy.flat,occlusion.flat):
            self.paving[len(self.vertices)]=float(ao)
            self.vertices.append((float(x),float(y),float(base+y*y*.00028)))
        for j in range(ny-1):
            for i in range(nx-1):
                k=start+j*nx+i
                indices=[k,k+1,k+1+nx,k+nx]
                self.faces.append((indices,True))
                self.uvs.append(self.tile([self.vertices[t][:2] for t in indices],finish))

    def contact(self,data):
        tree=BVHTree.FromPolygons([v.co[:] for v in data.vertices],[p.vertices[:] for p in data.polygons])
        tint=data.color_attributes.new(name="Proximity",type="FLOAT_COLOR",domain="CORNER")
        for face in data.polygons:
            n=face.normal
            centre=face.center
            u=n.orthogonal().normalized()
            v=n.cross(u)
            axes=(n,n*.53+u*.848,n*.53-u*.848,n*.53+v*.848,n*.53-v*.848)
            for loop in face.loop_indices:
                vertex=data.loops[loop].vertex_index
                shade=self.paving.get(vertex)
                if shade is None:
                    p=data.vertices[vertex].co
                    start=p+(centre-p).normalized()*.017+n*.011
                    shade=1.-.24*math.exp(-max(.0,p.z)*3.8)
                    for direction in axes:
                        d=tree.ray_cast(start,direction,2.4)[3]
                        if d is not None:shade-=.151/(1.+d*1.87)
                tint.data[loop].color=(max(.105,shade),)*3+(1.,)

    def publish(self,name):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        data=bpy.data.meshes.new(name)
        data.from_pydata([(x,-y,z) for x,y,z in self.vertices],[],[ids[::-1] for ids,s in self.faces])
        data.update()
        self.contact(data)
        for label,coords in (("Finish",self.uvs),("Metres",self.metric)):
            uv=data.uv_layers.new(name=label)
            for p,(_,smooth),tex in zip(data.polygons,self.faces,coords):
                p.use_smooth=smooth
                for loop,xy in zip(p.loop_indices,tex[::-1]):uv.data[loop].uv=xy
        model=bpy.data.objects.new(name,data)
        bpy.context.collection.objects.link(model)
        data.materials.append(bpy.data.materials.new("DistrictFinish"))
        # Create independent convex boxes without invoking an operator for every hull.
        for i,((x,y,z),(w,d,h)) in enumerate(self.colliders):
            label=f"UCX_{name}_{i:03}"
            shape=bpy.data.meshes.new(label)
            rise=self.rises.get(i,0.)
            shape.from_pydata([(x+u*w*.5,-y+v*d*.5,z+(t*h-v*rise)*.5) for t in (-1,1)
                              for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))],[],
                              [(3,2,1,0),(4,5,6,7)]+[(j,(j+1)%4,4+(j+1)%4,4+j) for j in range(4)])
            bpy.context.collection.objects.link(bpy.data.objects.new(label,shape))
        print("BLOCK",name,len(self.faces),len(self.colliders),flush=True)
        bpy.ops.export_scene.fbx(filepath=str(kit.out/(name+".fbx")),bake_anim=False,
                                axis_forward="-Y",axis_up="Z",mesh_smooth_type="FACE")


def promenade(m,name,v,h):
    b=m.b
    skin={"Reading":"oak","Arbor":"kelp","Cafe":"clay","Lookout":"indigo"}[name]
    b(0,0,h,22,46,.18,"fog" if v else "hull",True)
    for x in (-10.6,10.6):
        b(x,0,h-.13,.8,46,.38,skin)
    for y in ((-20,-7,6,19) if v else (-21,0,21)):
        b(0,y,h-.28,21.7,.43,.53,"basalt")
        b(0,y,h-.57,16,.14,.055,"milk")
    works.loggia(m,skin,h)
    for idx,y in enumerate((-14,12)):
        # Keep the entire window-side path, wet bays and food service clear.
        x=-9.68
        for s in (-1,1):
            b(x,y+s*2.04,1.02,.18,.16,2.28,"hull",True,.03)
            m.rod((x,y+s*2.04,1.48),(x+.77,y+s*2.04,2.18),.045,"brass")
        b(x+.34,y,2.22,1.11,4.34,.16,skin,False,.052)
        b(-9.69,y,2.045,.18,4.1,.11,"milk")
        b(x-.17,y,1.05,.12,3.98,2.1,"oak" if v else "sea",True,.05)
        if name=="Arbor":
            m.curved(x+.52,y,.36,1.02,3.6,.8,.26,"ceramic",True)
            for i in range(6):m.plant(x+.48,y-1.46+i*.59,.76,m.r.uniform(.47,.94),13)
        elif name=="Reading":
            m.curved(x+.5,y,.37,.95,3.36,.79,.21,"linen",True)
            b(x+.11,y,.98,.30,3.37,.69,skin,False,.065)
            b(x+.15,y,1.44,.33,3.64,.056,"basalt")
            m.books(x+.15,y+.33,1.47,2.11)
        elif name=="Cafe":
            b(x+.42,y,.79,1.05,3.76,.13,"oak",True,.035)
            for i in (-1,1):
                m.stool(x+1.37,y+i*1.04,skin)
                m.cylinder(x+.44,y+i*.97,[(.86,.093),(1.06,.073)],"ceramic",12)
            m.plant(x+.32,y,.85,.34,13)
        else:
            m.console(x+.18,y,1.,2.9)
            b(x+.44,y,.96,.92,3.43,.15,"indigo",True,.053)
            for i in range(11):
                b(x+.51,y-1.31+i*.26,1.05,.25,.12,.04,"aqua" if i%3 else "brass")
        if idx==v:
            for i in range(5):b(x+.39,y-1.66+i*.83,2.37,1.49,.064,.14,skin)


def shell(m,name,v,h):
    b=m.b
    accent={"Homes":"cedar","Ward":"sea","Archive":"oak","Farm":"kelp",
            "Kitchen":"clay","Observatory":"indigo","Gym":"saffron","Grove":"jade",
            "Workshop":"saffron","Depot":"clay","Water":"aqua","Assay":"copper"}[name]
    tall=name in ("Homes","Archive","Observatory")
    plant=name in ("Water","Workshop","Depot")
    open_air=name in ("Grove","Farm","Gym")
    base="basalt" if plant or name=="Observatory" else "fog" if v else "chalk"
    # Independent roof trays on two heights, broad barrel vaults, or a floating
    # canopy with a deep luminous coffer over the central lane.
    if open_air:
        for i in range(12):
            x=i*3-16.5
            z=h-.016*x*x
            m.b(x,0,z,3.02,46,.24,"fog" if i%3 else "ice")
            b(x-1.45,0,z-.33,.14,45.98,.48,"cedar" if name=="Grove" else "hull")
            if i in (3,8): b(x-1.45,0,z-.6,.09,44,.06,"milk")
    elif plant:
        for i in range(6):
            y=i*(46/6)-23+23/6
            b(0,y,h-(i%2)*.45,36,46/6,.50,"hull" if i%2 else "fog")
            b(0,y-3.65,h-.52,35.93,.31,.67,"basalt")
            b(0,y-3.65,h-.89,28,.12,.067,"milk")
    else:
        for s in (-1,1):
            b(s*12.5,0,h-.74,11,46,.38,base)
            b(s*7,0,h-.42,.28,46,1.19,accent)
            b(s*6.85,0,h-.64,.065,45.32,.12,"glow" if tall else "milk")
        b(0,0,h,14,46,.31,"hull" if tall else "fog")
        for k in range(5 if v else 9):
            y=(k-(2 if v else 4))*(8.9 if v else 5.42)
            b(0,y,h-.28,13.83,.35,.29,base)
    top=h-(4.3 if open_air else .8)
    for side in (-1,1):
        x=side*16.35
        for y in (-21.8,0,21.8):
            b(x,y,top*.5,.69,.77,top+.4,"hull",True,.12)
            b(x,y,1.07,.76,.84,1.75,accent,False,.09)
            m.beam((x,y,top-1.83),(x-side*3.2,y,top+.05),.32,.39,base)
        b(x,0,top-.38,.53,45.97,.8,base)
        if plant or tall:
            for y in (-16.07,-5.52,5.52,16.07):
                setback=1.16 if (y>0)==bool(v) else .0
                a=x-side*setback
                b(a,y,1.95,.45,7.18,4.18,base,True,.086)
                b(a+side*.24,y,1.99,.073,6.83,1.59,"window")
                b(a+side*.34,y,1.13,.39,7.06,.14,accent)
                for dy in (-2.85,-.98,.98,2.85):b(a+side*.32,y+dy,2.02,.15,.088,1.64,"hull")
                if tall:
                    b(a-side*1.4,y,4.32,4.91,8.26,.33,accent,False,.072)
                    b(a-side*1.47,y,6.03,2.9,7.86,3.22,base,False,.22)
                    b(a+side*.04,y,6.22,.18,6.85,1.55,"window")
                    b(a+side*.09,y,5.39,.29,6.88,.08,"glow")
                    for i in range(6 if v else 3):
                        b(a+side*.22,y-2.86+i*.43,6.14,.36,.09,2.6,"oak" if name=="Homes" else "hull")
        for y in (-10.8,10.8):
            for t in (-1,1):
                b(x,y+t*1.52,1.6,.55,.39,3.48,base,True,.083)
                b(x+side*.29,y+t*1.52,1.43,.072,.24,2.11,accent)
            b(x,y,3.07,.89,3.56,.83,"basalt",False,.11)
            b(x,y,2.632,.18,.90,.094,"milk")
            b(x-side*.48,y,2.99,.14,3.04,.28,accent)
        # Distinct secondary rhythms: sun fins, pipe runs or timber screens.
        if open_air:
            for i in range(5 if v else 9):
                y=side*(i*.61+1.72)
                b(x,y,top*.48,.74,.16,top,accent,True,turn=.28*side)
            m.curved(x,-side*16.25,.42,1.18,6.5,1.03,.53,"ceramic",True)
            for i in range(5):m.plant(x,-side*16.25-2.39+i*1.2,.93,.79,10)
        if plant:
            for i in (0,1):m.rod((x+side*.55,-22,4.83+i*.51),(x+side*.55,22,4.83+i*.51),.18,("copper","hull")[i])
    for y in (-13,13):
        b(0,y,h-.48,10.2,.58,.21,"ink",False,.05)
        b(0,y,h-.609,9.48,.31,.061,"milk")
        for x in (-4,4):b(x,y,h-.22,.12,.16,.35,"hull")


def neighborhood(name,v,h):
    m=Block(name+str(v))
    b=m.b
    if name in ("Reading","Lookout","Cafe","Arbor"):
        promenade(m,name,v,h)
        return m
    shell(m,name,v,h)
    works.rooms(m,name,v,h)
    # Four wings leave the two 3 m transverse aisles, a central spine and
    # the service strip behind existing shopfronts free for foot traffic.
    side=-1 if v else 1
    if name=="Grove":
        for x,y,t in [(-6,2,6.4),(7,-3,7.8),(-9,-17,5),(5,17,6.9),(10,3,4.8)]:
            x=x*side
            m.tree(x,y,t)
            for i in range(7):
                a=i*.42+v*1.7
                xx,yy=x+2.27*math.cos(a),y+2.27*math.sin(a)
                b(xx,yy,.43,.73,.94,.17,"oak",True,.047,a)
                b(xx,yy,.16,.4,.27,.51,"hull",True,turn=a)
            m.hoop(x,y,t+.23,2.38,.052,"glow")
            for a in (0,tau/3,2*tau/3):
                xx,yy=x+2.38*math.cos(a),y+2.38*math.sin(a)
                m.rod((xx,yy,t+.23),(xx,yy,h-.016*xx*xx),.027,"hull")
    elif name=="Observatory":
        x,y,z=side*6,0,4.9
        m.cylinder(x,y,[(-.1,3.7),(.31,3.7),(.38,3.49),(.87,3.13),(.94,3.13)],"indigo",36)
        m.colliders.append(((x,y,.47),(6.05,6.05,1.09)))
        for i in range(5):
            m.hoop(x,y,z,1.85+i*.45,.048 if i%2 else .078,("glow","brass","hull","aqua","copper")[i],
                   tilt=.32*i+v*.43,segments=52)
            a=i*2.49
            t=Matrix.Rotation(.32*i+v*.43,3,'Y')
            p=Vector((x,y,z))+t@Vector((math.cos(a),math.sin(a),0))*(1.85+i*.45)
            r=.13+.044*i
            m.cylinder(p.x,p.y,[(p.z+r*math.sin(j*tau/24),max(.008,r*math.cos(j*tau/24)))
                                  for j in range(-6,7)],("hull","clay","ice","jade","copper")[i],18)
        for j in range(48):
            a=tau*j/48
            b(x+3.17*math.cos(a),3.17*math.sin(a),.96,.25 if j%4==0 else .14,.035,.027,
              "glow" if j%4==0 else "brass",turn=a)
        m.hoop(x,y,.39,3.49,.048,"aqua",segments=64)
        m.hoop(x,y,1.01,1.13,.078,"brass")
        m.cylinder(x,y,[(.94,.51),(1.41,.36),(2.93,.084)],"bronze",18)
        m.cylinder(x,y,[(z+math.sin(i*tau/40)*1.45,max(.02,math.cos(i*tau/40)*1.45)) for i in range(-10,11)],"solar",32)
        m.rod((x,0,.85),(x,0,z),.105,"bronze")
        for i in (-1,0,1):
            m.counter(-6*side,i*4,3,"hull")
            m.console(-6*side,i*4,1.05,2.3)
            m.stool(-6*side+1.57,i*4,"indigo",.76)
        for y in (-17,17):
            for i in range(-2,3):
                m.curved(3.1*i,y+.4*abs(i),.35,2.9,1.,.76,.3,"hull",True)
                b(3.1*i,y+.4*abs(i)+.5,1.02,2.86,.34,.74,"linen",True,.084)
    elif name=="Homes":
        for i,(x,y) in enumerate([(-8,-2),(8,2),(-7,17),(8,-17)]):
            x=x*side
            roof=3.61 if i%2 else 4.18
            m.curved(x,y,roof,9,10.6,.44,1.51,"cedar" if v else "fog",True)
            b(x-3.49,y,roof/2,.36,9.04,roof+.3,"sand",True,.12)
            b(x,y+4.03,roof/2,7.1,.35,roof+.23,"hull",True,.083)
            for j in range(10):
                b(x-3.23,y-3.68+j*.54,1.77,.27,.14,3.66,"oak")
            b(x-.38,y+3.69,2.11,4.92,.35,1.48,"window")
            b(x-.38,y+3.43,1.31,5.1,.6,.13,"oak")
            m.curved(x-.4,y+2,.38,4.76,1.26,.83,.23,"sea" if i%2 else "linen",True)
            m.curved(x-.4,y+2.51,1.07,4.77,.35,.73,.15,"linen",True)
            m.curved(x+.17,y-.36,.53,2.42,1.19,.16,.52,"cedar")
            b(x+.17,y-.36,.17,1.46,.52,.58,"basalt",True)
            for j in (-1,1):
                m.rod((x+j*1.16,y,roof),(x+j*1.16,y,2.56),.027,"ink")
                m.cylinder(x+j*1.16,y,[(2.29,.37),(2.43,.36),(2.62,.16)],"glow",16)
            m.curved(x-.2,y-3.87,.45,4.81,1.,1.04,.39,"sea",True)
            for k in range(6):m.plant(x-2.12+k*.77,y-3.87,.98,m.r.uniform(.43,1.),12)
            if i==v:
                m.curved(x,y,roof+1.74,8.05,9.44,3.17,1.07,"chalk")
                m.curved(x,y,roof+2,8.17,9.49,1.38,1.07,"window")
                m.curved(x,y,roof+3.41,8.5,10.01,.21,1.18,"cedar")
    elif name=="Archive":
        for i,(x,y) in enumerate([(-10,2),(-6,2),(7,-1),(11,-1),(-6,17),(9,-17)]):
            x=x*side
            height=5.32 if i%3==v else 3.18
            b(x,y,height*.5,.72,7.1,height+.23,"cedar",True,.071)
            for k in range(1,int(height/.52)):
                b(x,y,k*.52,1.32,7.17,.065,"oak")
                if k<=4 and i<4:
                    m.books(x+.51,y+.94,k*.52+.033,2.74)
                    m.books(x+.51,y-1.96,k*.52+.033,2.53)
                else:
                    for j in (-1,1):b(x,y+1.71*j,k*.52+.24,1.08,3.14,.42,("indigo","sand","wine")[(k+i)%3])
            b(x,y,height+.16,1.21,6.8,.083,"glow")
        for x,y in [(-7*side,-16),(6*side,16)]:
            m.counter(x,y,6.4,"hull","oak")
            for j in (-2,0,2):
                m.console(x,y+j,1.05,1.2)
                m.stool(x+1.29,y+j,"wine",.68)
    elif name=="Ward":
        color="sea"
        for i,(x,y) in enumerate([(-9,0),(-7,-17),(6,17),(9,3),(8,-16)]):
            x=x*side
            m.curved(x,y,3.5,7.3,7,.34,1.3,"chalk")
            m.curved(x,y,3.29,4.9,4.75,.08,1.95,"ice")
            b(x-2.35,y,1.69,.56,5.65,3.62,color,True,.14)
            b(x-2.03,y,1.83,.17,4.68,2.81,"fog",False,.06)
            b(x,y+2.64,1.52,5.5,.17,3.33,"linen",True,.04)
            b(x-1.9,y,2.62,.17,4.12,.1,"milk")
            m.console(x-1.84,y+1.35,1.01,1.12)
            b(x,y,.48,.8,1.41,1.08,"hull",True,.093)
            m.curved(x,y,.98,1.28,2.72,.24,.29,"ice",True)
            m.curved(x,y+.86,1.17,1.04,.67,.19,.17,"linen")
            m.rod((x-1.69,y-.42,3.35),(x+.46,y-.42,2.54),.085,"hull")
            m.cylinder(x+.46,y-.42,[(2.33,.53),(2.47,.56),(2.59,.33)],"chalk",20)
            m.cylinder(x+.46,y-.42,[(2.306,.42),(2.332,.42)],"milk",20)
            for k in (-1,1):b(x-1.82,y-1.36,1.9,.08,.16 if k<0 else .72,.72 if k<0 else .16,"sea")
    elif name=="Farm":
        for a in (-1,1):
            for i in range(4):
                x,y=a*(6+v*2),i*4.6-6.9
                m.cylinder(x,y,[(-.18,1.12),(.53,1.43),(.72,1.43),(.83,.68),(6.9,.48)],"fog",16)
                m.colliders.append(((x,y,2.9),(2.31,2.31,6.2)))
                for j in range(4):
                    z=1.05+j*1.31
                    m.cylinder(x,y,[(z-.32,.78),(z,1.43),(z+.08,1.43)],"kelp",16)
                    m.hoop(x,y,z+.92,1.25,.052,"milk",segments=16)
                    for k in range(9):
                        angle=(k+j*.45)*tau/9
                        m.plant(x+1.04*math.cos(angle),y+1.04*math.sin(angle),z+.07,.52,6)
            m.counter(a*7,16*a,4.2,"kelp")
            m.console(a*7,16*a,1.06)
            for i in range(4):
                m.rod((a*(9+i*.4),-21,6.6),(a*(9+i*.4),21,6.6),.142,"hull" if i%2 else "copper")
    elif name=="Kitchen":
        for i,(x,y) in enumerate([(-9,-2),(7,0),(-8,16)]):
            x=x*side
            m.counter(x,y,7.4,"clay" if i==1 else "jade","oak")
            b(x-1.81,y,1.61,.63,7.38,3.44,"hull",True,.084)
            m.curved(x-.34,y,3.31,4.8,8.77,.49,1.08,"oak" if i%2 else "clay")
            b(x+.92,y,3.041,.11,7.8,.076,"glow")
            for j in range(-2,3):
                m.stool(x+1.51,y+j*1.28,"wine" if v else "sea",.69)
                m.cylinder(x,y+j*1.28,[(1.06,.21),(1.21,.28),(1.25,.29)],"ceramic",14)
                m.cylinder(x,y+j*1.28,[(1.25,.24),(1.26,.24)],"saffron",14)
                b(x-1.47,y+j*1.28,2.37,.12,1.17,.89,"screen" if j%2 else "solar")
            for k in range(13):
                b(x+1.97,y-3.76+k*.62,3.39,.16,.17,.59,"cedar")
        for x,y in [(8*side,17),(-7*side,-17),(7*side,-17)]:
            m.cylinder(x,y,[(-.1,.39),(.88,.42),(.9,1.74),(1.,1.74)],"oak",24)
            m.colliders.append(((x,y,.49),(2.93,2.93,1.1)))
            for i in range(6):m.stool(x+2.26*math.cos(i*tau/6),y+2.26*math.sin(i*tau/6),"sand",.62)
            m.plant(x,y,1.,.62)
    elif name=="Gym":
        for i in range(6):
            x,y=side*(-7-v*2),i*2.6-6.5
            b(x,y,.18,3.47,1.48,.56,"ink",True,.084)
            b(x,y,.49,3.21,1.24,.084,"grid")
            for s in (-1,1):
                b(x,y+s*.68,.48,3.56,.14,.13,"saffron")
                m.rod((x-1.28,y+s*.66,.51),(x-1.54,y+s*.66,1.52),.065,"hull")
            m.console(x-1.48,y,.77,1.34)
        for y in (-18,-4,4,17):
            x=side*(8 if y<0 else 6)
            for s in (-1,1):
                b(x,y+s*2.8,2.31,.41,.41,4.91,"indigo",True,.09)
                for j in range(6):
                    m.rod((x-.44,y+s*2.8,1.+j*.52),(x+.44,y+s*2.8,1.+j*.52),.086,"hull")
            b(x,y,4.65,.45,6.05,.49,"saffron")
            for s in (-1,1):
                m.rod((x,y+s*.64,4.5),(x,y+s*.64,2.47),.038,"ink")
                m.hoop(x,y+s*.64,2.15,.32,.043,"oak",tau/4,20)
    elif name=="Water":
        for i in range(3):
            for a in (-1,1):
                x,y=a*(7.35+v*1.35),(-17.32,0,17.32)[i]
                H=(6.7,4.9,5.6)[(i+v)%3]
                m.cylinder(x,y,[(-.1,2.62),(.61,2.79),(1.,2.2),(H-1.,2.2),(H-.4,1.89),(H,.6)],"hull",28)
                m.colliders.append(((x,y,H*.5),(4.47,4.47,H+.28)))
                for z in (1.14,1.47,H-1.2):
                    m.cylinder(x,y,[(z,2.23),(z+.2,2.23)],"copper" if z!=1.47 else "aqua",28)
                b(x+2.18,y,3.04,.14,.61,2.53,"ice")
                m.rod((x,y,H-.2),(x,y,7.36),.36,"copper")
                m.rod((x,y,7.34),(x-a*2.3,y,7.34),.36,"copper")
                works.gauge(m,x,y,a,H)
            if i==0:m.rod((x-2.3,-17.32,7.34),(x-2.3,17.32,7.34),.39,"copper")
        m.rod((-x+2.3,-17.32,7.34),(-x+2.3,17.32,7.34),.39,"copper")
    elif name=="Depot":
        for j,x in enumerate((-11,-6,7,12)):
            x=x*side
            for y in ((-17,1) if j<2 else (-1,17)):
                for dy in (-4.71,4.71):
                    for dx in (-1.49,1.49):
                        b(x+dx,y+dy,3.01,.22,.22,6.29,"hull")
                m.colliders.append(((x,y,3.),(3.25,9.78,6.37)))
                for k in range(3):
                    z=.31+k*2.02
                    b(x,y,z,3.38,9.72,.2,"saffron")
                    for i in range(-1,2):
                        if m.r.random()>.18:
                            m.case(x,y+3.03*i,z+.1,2.83,2.66,m.r.uniform(1.1,1.75),m.r.choice(("fog","clay","sea","indigo","bronze")))
        for j in range(4):m.case(8*side+(j%2)*2,-16+j//2*3,.02,1.78,2.57,1.32,"oak")
    elif name in ("Workshop","Assay"):
        works.process_rooms(m,name,v,h)
    else:
        raise KeyError(name)
    paving="planks" if name in ("Homes","Kitchen","Archive") else "service" if name in ("Depot","Workshop","Water") else "garden" if name in ("Grove","Farm") else "paving"
    m.floor(-17.91,17.91,-22.93,22.93,paving)
    return m



def lantern_court():
    m=Block("lantern")
    b=m.b
    # Splayed laminated arches carry an asymmetric louvre field. The
    # existing seven task lights hang underneath, clear of the lift route.
    for i,x in enumerate((52,58.6,65,71.5,78)):
        def vault(t):
            return (x+.64*math.sin(t*math.pi),4-12*math.cos(t*math.pi),4.18+3.86*math.sin(t*math.pi))
        for j in range(20):
            m.rod(vault(j/20),vault((j+1)/20),.18 if i%2 else .27,"cedar" if i%2 else "oak",10)
        for y in (-8,16):
            if i in (0,2,4):
                m.cylinder(x,y,[(-.14,.53),(.17,.55),(.37,.31),(3.43,.22),(4.16,.49)],"sea",20)
                m.colliders.append(((x,y,2.1),(.59,.59,4.48)))
                m.hoop(x,y,3.38,.24,.049,"glow",segments=16)
    for j in range(35):
        t=(j+.6)/36
        y=4-12*math.cos(t*math.pi)
        z=4.18+3.86*math.sin(t*math.pi)
        if 14<j<20:continue
        b(65.34,y,z+.23,27.9,.26,.12,"oak" if j%4 else "brass",False,.027)
    for x,y in [(60,-5.4),(73,-5.4),(65,8),(77,12),(56.8,6.8),(64,-1.6),(72.2,5.6)]:
        z=4.18+3.86*math.sqrt(1-((y-4)/12)**2)
        m.rod((x,y,4.13),(x,y,z+.24),.044,"copper")
        for k in range(4):
            m.hoop(x,y,3.58+k*.155,.74-.045*k,.035,"oak",segments=24)
        for k in range(16):
            a=k*tau/16
            m.rod((x+.74*math.cos(a),y+.74*math.sin(a),3.58),
                  (x+.609*math.cos(a),y+.609*math.sin(a),4.06),.024,"bronze")
    for x,y,h in [(54.7,10.8,5.8),(75.8,2.58,5.6),(55.6,-2.2,4.6)]:
        m.tree(x,y,h,1.33,True)
    # A tea island, unoccupied cups, back counter and recessed under-lighting.
    for y in (6.14,7.46):
        b(64,y,.84,6.17,.065,.057,"glow")
    for x in (62.2,65.9):
        m.cylinder(x,6.67,[(.982,.157),(1.02,.169)],"jade",18)
        m.cylinder(x,6.67,[(1.02,.085),(1.18,.104)],"ceramic",16)
        m.cylinder(x,6.67,[(1.181,.082),(1.184,.082)],"cedar",16)
    m.counter(57.42,6.72,5.3,"sea","oak")
    m.console(57.39,8.16,1.04)
    for i in range(5):
        m.cylinder(57.47,4.96+i*.45,[(1.05,.172),(1.38,.17),(1.44,.12)],("clay","ceramic","jade")[i%3],14)
    m.curved(64,12.6,.48,5.8,1.12,1.07,.52,"cedar",True)
    for i in range(8):m.plant(61.64+i*.7,12.6,1.02,m.r.uniform(.61,1.21))
    for i in (-1,0,1):m.stool(64+i*1.62,8.22,"sea",.62)
    m.floor(50.1,79.1,-8.9,16.9,"planks",.035,.32,[((64,6.3,.4),(6.3,2.8,.7))])
    return m


def glass_garden():
    m=Block("gardens")
    # Keep the bench approaches, the train turn and the path down the glass clear.
    for x,y,h in [(95.2,-14.7,6.6),(98.45,17,5.45),(95.4,1.11,4.8)]:
        m.tree(x,y,h,1.14,True)
    for i in range(10):
        t=i*.13+.18
        x=89.5+4*math.sin(t)
        z=3.89+2.03*math.cos(t)
        m.b(x,0,z,.16,31,.25,"oak" if i%3 else "sea")
    for y in (-14.7,1.11,13.88):
        m.rod((89.78,y,-.16),(89.78,y,5.96),.118,"sea")
        for j in range(12):
            def pt(i):
                return (89.5+4*math.sin(i*.121),y,3.88+2.03*math.cos(i*.121))
            m.rod(pt(j),pt(j+1),.12,"bronze")
        m.rod((93.44,y,4.21),(93.44,y,3.06),.035,"brass")
        m.cylinder(93.44,y,[(2.77,.48),(2.86,.47),(3.08,.14)],"glow",16)
    for y in (-15,11):
        for i in range(9):
            m.plant(97.58+i%3*.96,y-1.04+i//3*1.05,1.,m.r.uniform(.51,1.28),20)
        for z in (.16,.47):m.b(98.55,y,z,3.42,3.26,.07,"brass",False,.017)
    for x in (94.06,94.44):
        m.rod((x,7.6,.17),(x,7.6,2.33),.11,"copper")
        m.rod((x,7.6,2.3),(x,11.97,2.3),.092,"copper")
        m.rod((x,11.97,2.3),(x,11.97,.53),.092,"copper")
    m.floor(89.3,100.2,-16.9,18.7,"garden",.033,.26,[((98.55,y,.4),(3.35,3.2,.6)) for y in (-15,11)])
    return m


def kiln_market():
    m=Block("kiln")
    works.kiln(m)
    return m


def lining(use):
    # Wall-hung interiors fit inside the addressed room's open front. Nothing
    # here changes a hinge, hand target, sleeping pose or accessible floor.
    m=Block(use)
    b=m.b
    bed=use in ("Long","Short")
    meal=use in ("Tea","Dining","Galley")
    trim={"Long":"oak","Short":"sea","Tea":"jade","Dining":"copper","Galley":"clay",
          "Fitness":"saffron","Clinic":"ice","Plant":"sea","Stores":"hull","Lounge":"cedar"}[use]
    furniture=([((1.38,t,.4),(2.26,1.25,.74)) for t in (-2.22,.66)] if bed else
               [((x,0,.3),(.62,2.97,.56)) for x in (1.15,2.7,4.25)] if meal else [])
    m.floor(.07,5.64,-4.28,4.34,"planks" if bed or meal else "paving",.043,.19,furniture)
    for x in (.42,2.05,3.96,5.54):
        b(x,0,3.946,.112,8.58,.256,trim)
    for x in (.22,5.47):
        b(x,4.193,1.91,.28,.144,4.02,trim,False,.036)
    b(2.88,4.244,2.62,5.22,.124,.13,"glow" if meal or bed else "milk")
    b(2.88,4.24,2.88,5.21,.13,.36,trim)
    for i in range(12):
        b(.26,-3.89+i*.69,3.53,.213,.49,.63,trim if i%4 else "hull",False,.041)
    b(5.76,0,4.097,.12,8.88,.29,trim)
    b(5.79,0,3.906,.13,8.57,.069,"glow" if bed or meal else "ice")
    if bed:
        for y in (-2.22,.66):
            m.curved(1.57,y,2.56,2.98,2.08,.3,.21,trim)
            b(1.57,y,2.391,2.53,1.84,.07,"linen")
            for i in range(4):
                b(2.95,y-.72+i*.49,2.59,.24,.46,.34,"chalk" if i%3 else "fog",False,.045)
            for i in (-1,1):
                b(.28,y+i*.78,1.42,.21,.13,1.91,"oak" if use=="Long" else "hull",False,.036)
            b(1.4,y,2.37,1.87,.055,.038,"glow")
        if use=="Long":
            b(2.93,4.06,2.09,1.62,.45,.08,"oak")
            for k in range(4):
                b(2.32+.18*k,4.07,2.31,.14,.27,.35+.047*k,("linen","wine","oak","sea")[k])
            m.cylinder(3.41,4.08,[(2.13,.146),(2.3,.184)],"ceramic",14)
            m.plant(3.41,4.08,2.3,.375)
    elif meal:
        for y in (-1.1,0.,1.1):
            m.rod((2.62,y,3.98),(2.62,y,2.53),.022,"basalt")
            m.cylinder(2.62,y,[(2.26,.358),(2.46,.262),(2.58,.09)],trim,18)
            m.cylinder(2.62,y,[(2.212,.319),(2.26,.35)],"glow",18)
        for x in (1.15,4.25):
            for i in (-1,0,1):
                m.curved(x,i*1.04,.681,.66,.98,.072,.079,"linen" if use=="Tea" else trim)
        for z in (1.21,1.86):
            b(2.72,4.041,z,4.42,.44,.085,trim)
            for i in range(9):
                x=1.05+i*.41
                m.cylinder(x,4.055,[(z+.043,.123),(z+.33,.13),(z+.41,.069)],m.r.choice(("ceramic","copper","jade","wine")),12)
        b(2.7,1.48,1.02,.95,.27,.11,"oak")
        for x in (2.39,2.68,3.):
            m.cylinder(x,1.47,[(1.075,.083),(1.28,.085)],"ceramic",10)
    elif use=="Lounge":
        for x in (1.31,4.25):
            b(x,4.,1.4,1.72,.48,2.41,"cedar",False,.08)
            b(x,3.691,1.52,1.49,.17,1.61,"screen")
        for y in (-3.31,-2.68,-2.05):
            m.cylinder(.48,y,[(-.14,.29),(.64,.32)],"ceramic",16)
            m.plant(.48,y,.64,.49)
    elif use in ("Clinic","Fitness"):
        for i in range(5):
            b(.21,-3.48+1.13*i,1.7,.14,.98,1.43,"screen" if i==2 else "window")
            b(.293,-3.48+1.13*i,2.47,.044,.97,.046,trim)
        if use=="Clinic":
            for thick,length in ((.31,1.53),(1.53,.31)):
                b(2.69,4.1,1.65,thick,.18,length,"aqua")
    elif use=="Plant":
        for i in range(7):
            x=1.+i*.62
            m.rod((x,3.93,-.1),(x,3.93,2.47),.19,"copper" if i%2 else "hull")
            m.hoop(x,3.93,1.4,.23,.048,"jade",segments=12)
    else:
        for i in range(4):
            for j in range(2):m.case(1.11+1.12*i,3.79,.88*j,1.05,.84,.853,"clay" if i==2 else "hull")
    return m




def exchange(garden):
    m=Block("arrival" if garden else "transfer")
    b=m.b
    base="sea" if garden else "hull"
    accent="brass" if garden else "clay"
    works.lobby(m,garden)
    m.floor(44.,79.2,-19.,19.,"paving" if garden else "service",.04,.44,
            [((70,y,.38),(1.26,4.5,.8)) for y in (-7.8,7.8)]+
            [((54,y,.43),(4.8,6.5,.96)) for y in (-9.8,9.8)])
    # A clear, six-metre axis faces the platform. The canted portal carries
    # a two-sided address board and the overhead cable trays at both stops.
    for s in (-1,1):
        for x in (46.7,61.5,77.6):
            y=s*16.4
            m.cylinder(x,y,[(-.18,.66),(.31,.65),(.45,.37),(5.7,.34),(6.73,.61)],base,16)
            m.colliders.append(((x,y,3.32),(1.04,1.04,6.97)))
            for k in (0,1):m.hoop(x,y,1.15+k*.17,.383,.041,"brass",segments=16)
            m.beam((x,y,3.74),(x,y-s*4.12,6.89),.29,.47,accent)
        for x in (48.6,76.7):
            b(x,s*3.62,3.42,.58,.97,7.12,"basalt",True,.087)
            b(x,s*3.62,1.68,.63,1.,2.86,base,False,.082)
            b(x+.335,s*3.62,1.97,.065,.23,1.54,"aqua" if garden else "glow")
            m.beam((x,s*3.62,3.34),(x,0,6.31),.24,.38,"hull")
        b(62.65,s*3.62,6.91,32.22,.91,.58,base,False,.06)
        b(62.65,s*3.62,6.61,31.83,.18,.052,"milk")
        for x in (51,57,64,71,75):
            b(x,s*2.13,.087,2.96,.075,.032,accent)
    for x in (48.6,76.7):
        m.curved(x,0,4.12,.52,7.86,1.18,.24,"ink")
        b(x,0,3.51,.36,6.25,.059,"aqua" if garden else "glow")
    for x in (46.7,61.5,77.6):
        b(x,0,6.81,.51,34.52,.38,"hull")
    for s in (-1,1):
        y=s*7.8
        for x in (55.,70.):
            b(x,y,5.76,1.28,5.14,.21,"basalt",False,.073)
            b(x,y,5.628,.57,4.94,.068,"milk")
            for d in (-2.27,2.27):m.rod((x,y+d,5.86),(x,y+d,7.36),.055,"hull")
        if garden:
            # Oversailing, layered eaves on a warm slatted soffit.
            m.curved(61.8,s*9.69,7.43,34.38,17.51,.68,4.61,"sea")
            m.curved(61.8,s*9.69,7.02,33.94,17.01,.19,4.51,"cedar")
            for j in range(27):
                b(46.2+j*1.2,s*9.61,6.84,.19,13.61,.32,"oak")
            m.tree(53.,s*9.5,5.5,1.82,True)
            for j in range(15):
                t=(j-7)*.31
                x=53+3.13*math.cos(t)
                a=s*9.5+3.13*math.sin(t)
                b(x,a,.49,.82,.94,.24,"oak",True,.036,t)
                b(x,a,.19,.5,.38,.63,"hull",True,turn=t)
            for x in (62.,65.):
                b(x,y,1.34,.79,5.34,2.88,"cedar",True,.087)
                for k in range(1,5):
                    z=k*.56
                    b(x,y,z,1.49,5.22,.057,"oak")
                    m.books(x+.54,y-.9,z+.032,2.43)
                    m.books(x+.54,y+1.34,z+.032,1.66)
            m.curved(69.24,y,.81,.73,4.52,.17,.29,"oak",True)
            for k in (0,1):
                b(69.24,y-1.84+3.68*k,.35,.46,.24,.87,"hull",True)
            m.cylinder(69.25,y,[(.91,.13),(1.13,.17)],"ceramic",16)
            m.plant(69.25,y,1.13,.37)
        else:
            # Baggage rollers, fixed check-in desks, diverters and a service
            # catwalk with rails occupy only the inboard side of the platform.
            b(61.86,s*10.14,7.39,33.8,15.85,.69,"hull",False,.12)
            for k in range(8):
                x=46.7+k*4.27
                b(x,s*10.18,6.89,.42,15.96,.54,"clay" if k%3==0 else "basalt")
                m.rod((x,s*4.23,6.55),(x,s*16.71,6.55),.113,"copper")
            b(53.21,y,.35,4.47,9.19,.91,"hull",True,.08)
            works.baggage(m,y,s)
            m.counter(61.,y,6.22,"hull")
            for k in (-1,1):
                m.console(61.14,y+1.46*k,1.05,1.67)
                b(61.,y+1.46*k,3.21,1.7,2.68,.36,"clay",False,.057)
                m.rod((61.,y+1.46*k,3.21),(61.,y+1.46*k,6.97),.097,"hull")
            for k in range(5):
                x=67.12+1.58*k
                b(x,s*13.,1.21,1.46,1.31,2.58,"hull",True,.07)
                for j in range(3):
                    b(x,s*12.322,.42+.76*j,1.26,.11,.65,"clay" if (j+k)%4==1 else "fog",False,.039)
                    b(x+.45,s*12.25,.45+.76*j,.23,.065,.12,"ink")
            m.curved(69.,y,.42,.87,4.32,.96,.27,"indigo",True)
        for x in (64.,73.):
            for offset in (-1.53,1.53):
                m.rod((x,y+offset,6.47),(x,y+offset,7.09),.085,"hull")
    return m


def main():
    requested = sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
    if not requested or "Drive" in requested: works.machines(Block)
    for name, height in catalog.items():
        if requested and name not in requested: continue
        for v in (0,1):
            mesh=neighborhood(name,v,float(height)-1.15*v)
            mesh.publish("SM_"+name+str(v))
    for name,make in (("LanternCourt",lantern_court),("GlassGarden",glass_garden),("KilnMarket",kiln_market)):
        if not requested or name in requested: make().publish("SM_"+name)
    for use in "Long Short Lounge Tea Dining Galley Plant Stores Clinic Fitness".split():
        if not requested or "Lining" in requested: lining(use).publish("SM_Lining"+use)
    for name in ("ReadingHall","BaggageHall"):
        if not requested or name in requested: exchange(name=="ReadingHall").publish("SM_"+name)


if __name__ == "__main__":
    main()
