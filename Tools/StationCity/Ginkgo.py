"""Blender 5.3 | Tideport, west promenade. Metres from the pressure windows.
+Y follows the rim, +X points inland. See GinkgoStreet.h for mounting datums.
"""
from pathlib import Path
import sys
from math import cos,sin,pi,tau,sqrt
sys.path.insert(0,str(Path(__file__).resolve().parent))
import Blocks as B
import GinkgoLayout as layout
import GinkgoTransit as transit
from GinkgoCraft import Craft, grow_tree, plant_border, pillow, bedding, shawl, towel, utensils
from mathutils import Vector

B.kit.out=B.kit.out.parent/"Ginkgo"
B.kit.out.mkdir(exist_ok=True)
B.finishes+=("ginkgo honey goldleaf shadowleaf water navy quilt plaster "
             "rose lamp paper walnut mossstone rope chalkstone cotton "
             "lemon curtain bronzeleaf evergreen ivy sage blush flax piping pebble glint porcelain").split()
# Keep UV0 as an index with margins. UV1 remains in local metres.
W=8.40
H=3.45
Y=29.40


class Model(Craft,B.Block):
    def __init__(self,seed=824):
        super().__init__(seed)
        self.vegetation=False

    def hit(self,x,y,z,w,d,h):
        self.colliders.append(((x,y,z),(w,d,h)))

    def contact(self,data):
        if not self.vegetation:
            super().contact(data)
            return
        tint=data.color_attributes.new(name="Proximity",type="FLOAT_COLOR",domain="CORNER")
        for poly in data.polygons:
            t=min(1.,.594+.048*poly.center.z+.071*sin(poly.center.x*5.8+poly.center.y*2.83)+.047*sin(poly.center.z*7.1))
            for j in poly.loop_indices:
                tint.data[j].color=(t,t,t,1.)

    def arch(self,x,y,z,w,d,h,r,mat):
        # Vertical rounded panel facing -X.
        v=[]
        for i,(a,b) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for j in range(6):
                angle=(i+j/5)*pi/2
                v.append((y+a*(d/2-r)+r*cos(angle),z+b*(h/2-r)+r*sin(angle)))
        self.rings([[(u,a,b) for a,b in v] for u in (x-w/2,x+w/2)],mat)

    def strip(self,start,end,r,mat="brass",n=10):
        self.rod(start,end,r,mat,n)

    def tube(self,points,r,mat="brass",n=10):
        for a,b in zip(points,points[1:]):self.strip(a,b,r,mat,n)

    def sphere(self,x,y,z,r,mat,scale=1):
        self.cylinder(x,y,[(z+r*scale*sin(a),r*cos(a)) for a in [-1.53+k*3.06/16 for k in range(17)]],mat,24)
        if mat in ("lemon","saffron"):
            self.strip((x,y,z+r*scale*.93),(x+.005,y,z+r*scale*1.034),.008,"kelp",7)

    def sconce(self,x,y,z,facing=-1):
        self.arch(x,y,z,.085,.305,.54,.115,"bronze")
        x+=facing*.13
        self.cylinder(x,y,[(z-.23,.096),(z-.16,.112),(z+.15,.112),(z+.20,.096)],"lamp",12)
        for s in (-1,1):
            self.cylinder(x,y,[(z+s*.15,.14),(z+s*.19,.14),(z+s*.246,.081)],"bronze",16)
            for dy in (-.09,.09): self.strip((x+s*.08,y+dy,z-.17),(x+s*.08,y+dy,z+.17),.009,"bronze",6)
        self.hoop(x,y,z,.118,.009,"bronze",segments=16)

    def leafy(self,x,y,z,r,h,mat="fern",n=20):
        for j in range(n):
            a=j*2.4
            s=self.r.uniform(.36,1.)
            self.leaf((x+.22*r*s*cos(a),y+.22*r*s*sin(a),z),a,r*s,r*self.r.uniform(.067,.176),h*(1.29-s),
                      self.r.choice([mat,"sage","fern","leaf","evergreen"]))

    def pot(self,x,y,z,r=.14):
        self.cylinder(x,y,[(z,r*.72),(z+r*1.27,r),(z+r*1.35,r*1.05),(z+r*1.45,r*1.05)],self.r.choice(["clay","linen","ceramic","sea"]),16)
        self.cylinder(x,y,[(z+r*1.45,r*.92),(z+r*1.47,r*.92)],"bark",12)
        self.leafy(x,y,z+r*1.46,r*1.9,r*3.35,n=15)

    def hanging(self,x,y,z,n):
        for i in range(n):
            dy=y+self.r.uniform(-.38,.38)
            last=(x,dy,z)
            length=self.r.randint(4,11)
            for j in range(length):
                pos=(x-.04*sin(j+i),dy+.08*sin(i+j*.7),z-.10*(j+1))
                self.strip(last,pos,.011,"kelp",5)
                self.leaf(pos,j*2.6,.145,.063,-.11,self.r.choice(("ivy","sage","ivy","evergreen")))
                last=pos

    def cup(self,x,y,z,r=.049,mat="ceramic"):
        self.cylinder(x,y,[(z,.69*r),(z+.006,.74*r),(z+.021,.848*r),(z+.056,.978*r),(z+.095,r),(z+.099,r*.93),(z+.078,.88*r)],mat,20)
        self.cylinder(x,y,[(z+.078,.86*r),(z+.079,.86*r)],"bark",16)
        self.hoop(x,y+r,z+.057,.031,.006,mat,pi/2,24)
        self.hoop(x,y,z+.087,r*.995,.0016,"brass",segments=32)

    def table(self,x,y,z,d=1.65):
        self.b(x,y,z+.762,.84,d,.094,"oak",False,.038)
        self.hit(x,y,z+.397,.802,d,.814)
        for dx in (-.31,.31):
            for dy in (-d*.42,d*.42):
                self.rod((x+dx*1.12,y+dy,z),(x+dx,y+dy,z+.73),.033,"walnut",8,.053)
        self.cup(x+.17,y-.48,z+.809)
        self.cup(x-.22,y+.34,z+.809,.055,"sea")
        self.cylinder(x,y,[(z+.813,.096),(z+.822,.116),(z+.845,.15),(z+.869,.175),(z+.896,.193),(z+.91,.189),(z+.897,.18),(z+.865,.146),(z+.833,.081)],"porcelain",40)
        for k in range(6):
            self.sphere(x+.096*cos(k*1.26),y+.096*sin(k*1.26),z+.905,.06,"saffron" if k%3 else "lemon",.92)
        self.sphere(x,y,z+.974,.058,"saffron")
        for i,color in enumerate(["indigo","paper","rose","linen"]):
            self.b(x-.096,y-.33,z+.818+.016*i,.21,.265,.014,color,False,.004,i*.06)

    def chair(self,x,y,z,s):
        self.curved(x,y,z+.438,.47,.474,.078,.072,"oak")
        for dy in (-.195,.195):
            self.strip((x+s*.208,y+dy,z),(x+s*.208,y+dy,z+.84),.026,"walnut")
            self.strip((x-s*.218,y+dy,z),(x-s*.155,y+dy,z+.436),.024,"walnut")
        self.b(x+s*.211,y,z+.79,.061,.465,.201,"oak",False,.03)
        self.hit(x,y,z+.392,.42,.45,.795)


def paving():
    m=Model()
    b=m.b
    for a,end in ((.26,5.77),(8.03,22.94)):
        if a>8:
            # The station hall has an actual stairwell cut through the bearing deck.
            for x0,x1,y0,y1 in [(a,14.8,-Y,Y),(21.52,end,-Y,Y),(14.8,21.52,-Y,-26.4),(14.8,21.52,-24.,Y)]:
                b((x0+x1)/2,(y0+y1)/2,-.162,x1-x0,y1-y0,.30,"hull",True)
        else:b((a+end)/2,0,-.162,end-a,Y*2,.30,"hull",True)
        # Broad porcelain pavers. Subdivide them for the contact term.
        for i in range(49):
            y=(i-24)*1.2
            for j in range(round((end-a)/1.1)):
                w=(end-a)/round((end-a)/1.1)
                lo=a+j*w;hi=lo+w
                if -26.5<y<-23.9 and lo<21.52 and hi>14.8:
                    l=max(14.8,lo);h=min(21.52,hi)
                    if abs(y+25.2)>.65:
                        b((l+h)*.5,y+(-.3 if y<-25 else .3),-.014,h-l-.005,.594,.028,"paving")
                    if lo<14.8:hi=14.8
                    elif hi>21.52:lo=21.52
                    else:continue
                b((lo+hi)*.5,y,-.014,hi-lo-.005,1.194,.028,"paving" if j%4 else "chalkstone")
    return m


def street():
    m=Model()
    b=m.b
    for x in [1.38,4.96,8.94,12.39]:
        for off in (-.048,.048):
            b(x+off,0,.001,.033,Y*2,.004,"bronze")
    for x in [5.79,8.01]:
        b(x,0,-.109,.25,Y*2,.23,"basalt")
        for j in range(42):
            b(x,(j-20.5)*1.4,.018,.28,1.392,.075,"sand",False,.017)
        # Solid boundaries in the gaps between the three crossing decks.
        for a,d in [(-Y,-22.34),(-19.66,-1.34),(1.34,19.66),(22.34,Y)]:
            m.hit(x,(a+d)/2,.24,.18,d-a,.70)
            b(x,(a+d)/2,.115,.22,d-a,.135,"fog",False,.014)
            b(x,(a+d)/2,.178,.188,d-a,.018,"brass")
    for y in [-Y,Y]:
        b(6.90,y,.02,2.28,.20,.35,"fog",True,.028)
    for y in [-21,0,21]:
        b(6.9,y,-.034,2.54,2.58,.155,"walnut",True)
        for i in range(14):b(6.9,y+.179*(i-6.5),.051,2.32,.174,.035,"oak",False,.008)
        for s in [-1,1]:
            v=y+s*1.27
            b(6.9,v,.205,2.48,.066,.35,"hull",True)
            for k in range(5):
                x=5.72+k*.59
                b(x,v,.46,.042,.067,.806,"bronze",False,.008)
            for z,r in [(.49,.014),(.62,.014),(.84,.033)]:
                m.strip((5.68,v,z),(8.12,v,z),r,"bronze" if z<.8 else "oak")
            for x in [5.84,7.94]:
                b(x,v,.24,.092,.081,.24,"glow")
    # Ground floor pilasters and the two full-depth rear balconies.
    b(22.854,0,5.56,.219,58.8,11.13,"plaster",True)
    for i in range(-3,4):
        y=i*W
        for j in (1,2,3):
            z=j*H
            if i==0 and j<3:continue
            b(17.7,y,z-.134,10.42,W,.268,"hull",True)
            b(17.7,y,z-.243,10.38,W-.016,.098,"chalk",False,.032)
            b(17.7,y,z-.005,10.34,W-.01,.01,"planks")
        if i:
            for j in (1,2):
                z=j*H
                b(21.48,y,z+3.125,.52,6.5,.098,"hull")
                b(21.48,y,z+3.066,.19,6.2,.047,"milk")
                b(22.69,y,z+1.22,.13,8.4,.125,"oak")
                for side in [-1,1]:
                    b(22.672,y+side*2.88,z+1.51,.112,.344,3.0,"hull")
                    m.sconce(22.54,y+side*2.88,z+2.)
        b(18.2,y,12.69,9.4,8.39,5.16,"hull")
        for z in (10.73,11.59,12.18):
            m.strip((13.48,y-4.19,z),(13.48,y+4.19,z),.19,"bronze" if z==12.18 else "sea")
        b(13.39,y,11.46,.53,.193,2.1,"basalt")
        # Roof soffit and a single warm, linear skylight to each structural bay.
        b(7.01,y,13.17,13.13,W,.49,"hull")
        for x,w in [(3.74,3.73),(10.69,5.26)]:
            b(x,y,12.92,w,W-.13,.208,"plaster",False,.079)
            for dx in [-.53,-.25]:b(x+dx,y,12.80,.157,W,.06,"saffron")
        b(6.78,y,12.91,1.96,W-.36,.08,"paper")
        b(6.78,y,12.83,1.24,W-.56,.12,"lamp",False,.044)
        for dy in [-2.9,-1.64,0,1.64,2.9]:b(6.78,y+dy,12.73,2.5,.105,.17,"bronze")
    return m


def canal():
    m=Model()
    # Dense metre UVs and a single unbroken water surface for the wave shader.
    m.b(6.9,0,-.042,2.19,Y*2-.15,.012,"water")
    return m


def rib():
    m=Model()
    b=m.b
    # Curved truss profiles, traced as layered continuous plates in XZ.
    for j,(low,high,thick,mat) in enumerate(((0.,1.04,.86,"hull"),(.06,.97,.92,"chalk"),(.2,.76,.943,"plaster"),(.785,.83,.954,"bronze"))):
        def band(k):
            p=[(.42+k,-.22),(.42+k,9.51)]
            for i in range(1,13):
                a=i*pi/24
                p.append((3.64-(3.22-k)*cos(a),9.51+(3.22-k)*sin(a)))
            p+=[(10.32,12.73-k)]
            for i in range(1,13):
                a=i*pi/24
                p.append((10.32+(3.22-k)*sin(a),9.51+(3.22-k)*cos(a)))
            p+=[(13.54-k,-.22)]
            return p
        m.rings([[(x,-thick/2,z),(x,thick/2,z),(u,thick/2,v),(u,-thick/2,v)] for (x,z),(u,v) in zip(band(low),band(high))],mat,True)
    for x,s in [(1.43,1),(12.53,-1)]:
        m.hit(x-s*.41,0,5.35,.88,.87,11.)
        for z in (1.06,3.22,8.43,8.81,9.38):
            b(x-s*.43,0,z,.992,.99,.22 if z<8.7 else .113,"sea" if z<2 else "saffron",False,.024)
        m.arch(x,.0,5.74,.126,.631,3.86,.29,"bronze")
        m.arch(x+s*.058,.0,5.74,.124,.51,3.74,.245,"basalt")
        m.arch(x+s*.095,.0,5.74,.116,.33,3.58,.155,"ink")
        for h in [.56,2.99,3.61,7.96,9.09]:
            for yy in [-.29,.29]:m.strip((x,yy,h),(x+s*.114,yy,h),.041,"bronze",8)
        m.sconce(x+s*.046,0,2.08,s)
    for y in (-.42,.42):
        for x in (4.1,6.9,9.5):b(x,y,12.199,.34,.136,.757,"hull",False,.022)
    # Window seating, floor skirting, handrails and conduits.
    b(.55,4.2,.307,.607,7.63,.665,"hull",True)
    for h in (.8,1.14):
        m.strip((.99,.389,h),(.99,8.01,h),.044,"bronze" if h<1. else "walnut")
    for dy in (1.,4.2,7.39):b(.99,dy,.567,.069,.062,1.17,"bronze")
    for z in (5.47,10.53):b(.49,4.2,z,.45,7.61,.355,"chalk")
    for x in (2.22,2.59):
        m.strip((x,0,11.72),(x,8.4,11.72),.133,"sea")
        for y in (.69,4.2,7.73):m.strip((x,y,11.72),(x,y+.14,11.72),.169,"bronze")
    return m


def bench():
    m=Model()
    for t in [-1,1]:
        y=t*1.24
        m.b(0,y,.26,.56,.094,.5,"hull",False,.025)
        m.strip((-.224,y,.22),(-.351,y,.88),.033,"bronze")
    for i in range(6):
        m.b((i-2.5)*.091,0,.493,.084,3.08,.057,"oak",False,.012)
    for i in range(3):m.b(-.302-i*.022,0,.637+i*.108,.061,3.08,.093,"walnut",False,.017)
    m.hit(0,0,.273,.56,2.96,.546)
    return m


def publish(models):
    parts=sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
    for name,builder in models.items():
        if not parts or name in parts:
            model=builder()
            layout.verify_mesh(name,model)
            model.publish("SM_Ginkgo"+name)


def stairs():
    m=Model()
    b=m.b
    # Long straight stair from the middle bridge. Return flight in its own
    # slot, with a full-width rear landing at each gallery and no floor lid.
    for i in (1,2):
        z=i*H
        b(21.37,0,z-.134,2.74,W,.268,"planks",True)
        b(13.21,0,z-.134,1.58,W,.268,"planks",True)
        b(16.97,-2.73,z-.134,6.06,2.94,.268,"planks",True)
        if i==1:
            b(16.97,2.73,z-.134,6.06,2.94,.268,"planks",True)
        else:
            b(16.97,.121,z-.134,6.06,2.762,.268,"planks",True)
            b(16.97,3.96,z-.134,6.06,.483,.268,"planks",True)
    def guard(x0,y0,x1,y1,z):
        b((x0+x1)/2,(y0+y1)/2,z+.32,abs(x0-x1)+.068,abs(y0-y1)+.068,.664,"sea",True)
        m.strip((x0,y0,z+1.09),(x1,y1,z+1.09),.053,"oak")
        m.strip((x0,y0,z+.805),(x1,y1,z+.805),.02,"bronze")
        for j in range(4):
            x=x0+(x1-x0)*j/3;y=y0+(y1-y0)*j/3
            b(x,y,z+.78,.057,.054,.62,"bronze")
    for i,(x0,s,y) in enumerate(((14.,1,0.),(20.,-1,2.61))):
        z=i*H
        for j in range(20):
            x=x0+s*(j+.5)*.3;up=z+(j+1)*H/20
            b(x,y,up-.133,.302,2.02,.24,"hull",True)
            b(x,y,up-.014,.308,2.04,.029,"oak")
            b(x-s*.134,y,up-.034,.041,2.03,.065,"brass")
            if j%3==0:b(x-s*.154,y,up-.092,.017,1.62,.024,"glow")
        for dy in (-1.042,1.042):
            a=y+dy
            m.beam((x0,a,z-.14),(x0+6*s,a,z+H-.14),.22,.262,"sea")
            for j in range(11):
                t=j*.1;x=x0+t*s*6
                b(x,a,z+H*t+.46,.084,.094,1.21,"hull",True,.011)
            for d in (.27,.59,.74,1.058):
                m.strip((x0,a,z+d),(x0+s*6,a,z+d+H),.049 if d>1 else .021,"oak" if d>1 else "brass")
            guard(14.02,a,19.98,a,z+H)
        # End of the floor cut at the low end of each staircase.
        guard(x0,y-1.06,x0,y+1.06,z+H)
        b(17.,y,z+H+2.79,4.,.168,.104,"glow")
    for i in (1,2):
        guard(12.55,-3.92,12.55,3.92,i*H)
        for y in (-3.54,-2.,2.,3.54): b(12.56,y,i*H+1.57,.19,.152,3.11,"oak",False,.026)
    for s in [-1,1]:
        b(13.08,2.62*s,1.71,.241,3.13,3.42,"plaster",True)
        b(13.,1.12*s,1.53,.35,.22,3.2,"sea",True,.03)
        m.sconce(12.82,1.47*s,1.89)
        b(13.04,4.12*s,5.18,.47,.156,10.26,"bronze",True)
        b(16.7,4.12*s,1.634,6.96,.156,3.26,"walnut",True)
        b(21.21,4.12*s,1.71,3.06,.16,3.43,"plaster",True)
    b(13.0,0,2.976,.381,2.64,.54,"sea",True,.045)
    b(22.61,0,5.06,.09,6.97,2.83,"plaster")
    for y in [-2.12,.95,3.]:
        m.sconce(22.44,y,5.33)
    return m


def galley(m,x,y,z,length=4.5,open_shelves=False):
    b=m.b
    # Cabinet wall looking toward +Y. Porcelain splashback, sink, induction
    # hob, copper rail, handled drawers, china and a kettle.
    b(x,y,z+.435,length,.68,.87,"walnut",True,.033)
    b(x,y,z+.895,length+.05,.746,.084,"chalkstone",False,.036)
    b(x,y-.265,z+1.454,length,.123,1.085,"navy")
    if open_shelves:
        b(x,y-.287,z+2.356,length,.111,.935,"walnut")
        for x0 in (x-length*.5,x-.73,x+.82,x+length*.5):
            b(x0,y-.057,z+2.354,.041,.482,.97,"oak",False,.008)
        for k in range(3):
            b(x,y-.042,z+1.897+k*.446,length,.507,.059,"oak",False,.012)
        for j in range(13):
            x0=x-1.966+j*.332
            if j in (0,4,8):continue
            for level in range(2):
                h=z+1.929+level*.446
                if (level+j)%4==1:
                    for i in range(3):
                        m.cylinder(x0,y,[(h+.056*i,.062),(h+.056*i+.069,.132),(h+.056*i+.08,.127),(h+.056*i+.08,.113),(h+.056*i+.042,.081)],"ceramic",16)
                elif level:
                    c=("sea","rose","linen","bronze")[j%4]
                    m.cylinder(x0,y,[(h,.083),(h+.018,.091),(h+.217,.091),(h+.235,.066)],c,14)
                    m.cylinder(x0,y,[(h+.232,.079),(h+.252,.079)],"oak",14)
                    b(x0,y+.088,h+.125,.089,.008,.075,"paper")
                else:
                    m.cup(x0,y,h,.068,"ceramic" if j%2 else "sea")
        for x0 in (x-1.98,x+.92):
            m.pot(x0,y,z+1.93,.124)
        m.hanging(x-1.97,y+.171,z+1.986,7)
        m.strip((x-.78,y-.04,z+1.684),(x+1.624,y-.04,z+1.684),.018,"brass")
        utensils(m,x+.164,y-.04,z+1.684)
        towel(m,x-.285,y-.04,z+1.684,.345,.435,"curtain")
        for j in range(2):
            m.strip((x-1.08+j*1.865,y+.342,z+.736),(x-1.08+j*1.865,y+.431,z+.736),.018,"bronze")
        m.strip((x-1.08,y+.43,z+.736),(x+.789,y+.43,z+.736),.02,"bronze")
        towel(m,x-.619,y+.43,z+.736,.384,.478,"rose")
    else:
        b(x,y-.072,z+2.335,length,.46,.91,"oak",True,.027)
    for j in range(7):
        X=x+(j-3)*length/7
        if not open_shelves:
            b(X,y+.18,z+2.344,length/7-.023,.054,.864,"oak",False,.019)
            b(X+.16,y+.232,z+2.094,.023,.039,.247,"bronze")
        for k in range(3):
            b(X,y+.348,z+.236+k*.247,length/7-.022,.044,.223,"plaster" if open_shelves else "oak",False,.013)
            b(X,y+.384,z+.274+k*.247,.28,.027,.027,"bronze",False,.004)
    b(x,y+.086,z+1.864,length-.28,.115,.025,"lamp")
    X=x+length*.21
    b(X,y+.06,z+.944,.79,.537,.015,"fog",False,.009)
    b(X,y+.042,z+.955,.707,.427,.011,"ink")
    m.tube([(X,y-.184,z+.93)]+[(X,y-.048-.136*cos(pi*i/14),z+1.224+.135*sin(pi*i/14)) for i in range(15)]+[(X,y+.088,z+1.192)],.018,"brass",12)
    X=x-length*.155
    b(X,y,z+.948,.69,.56,.036,"ink",False,.013)
    for dx in (-.168,.168):
        for dy in (-.123,.123):
            m.hoop(X+dx,y+dy,z+.972,.105,.006,"fog",segments=24)
    X-=.157
    m.cylinder(X,y,[(z+.97,.129),(z+.987,.148),(z+1.014,.157),(z+1.078,.161),
                    (z+1.141,.151),(z+1.182,.141),(z+1.204,.129),(z+1.218,.11)],"porcelain",48)
    m.cylinder(X,y,[(z+1.219,.114),(z+1.223,.113),(z+1.236,.098),(z+1.252,.055),(z+1.256,.021)],"porcelain",40)
    m.sphere(X,y,z+1.276,.031,"walnut",.775)
    m.rod((X+.07,y,z+1.033),(X+.245,y,z+1.205),.072,"porcelain",24,.029)
    m.rod((X+.237,y,z+1.197),(X+.262,y,z+1.222),.029,"bronze",24,.032)
    m.rod((X+.255,y,z+1.215),(X+.264,y,z+1.224),.024,"ink",24)
    m.hoop(X,y,z+1.207,.125,.006,"bronze",segments=36)
    m.tube([(X+.144*cos(pi*i/14),y,z+1.163+.192*sin(pi*i/14)) for i in range(15)],.019,"walnut",12)
    for i in range(3):m.cup(x-.043+i*.14,y-.068,z+.94,.057,"indigo" if i==1 else "paper")
    m.pot(x-length*.39,y,z+.94,.117)
    for j in range(5):
        X=x+length*.411-.14*j
        m.cylinder(X,y,[(z+2.81,.062),(z+2.86,.081),(z+2.98,.086)],"bronze" if j%2==0 else "sea",12)


def home():
    m=Model()
    b=m.b
    for s in (-1,1):
        b(3.58,s*4.11,1.58,7.15,.164,3.19,"plaster",True)
        b(3.55,s*3.996,.129,7.14,.078,.245,"walnut")
        b(3.55,s*3.975,3.003,7.14,.156,.234,"sea",False,.027)
    # Street window, balcony door and the upper gallery entrance. Opening to
    # the rear corridor spans -0.55 to +1.15. Its moving leaf lives in UE.
    for y0,y1 in [(-4.06,-.55),(1.15,4.06)]:
        b(7.08,(y0+y1)/2,1.60,.205,y1-y0,3.21,"plaster",True)
    b(7.08,.30,2.81,.23,1.70,.73,"sea",True)
    for y in (-.58,1.18):
        b(7.08,y,1.22,.419,.129,2.46,"sea",True,.02)
        b(7.31,y,1.99,.032,.053,.41,"lamp")
    b(6.52,-2.38,1.41,.787,3.07,2.88,"walnut",True)
    for k in range(4):
        b(6.109,-1.26-k*.745,1.455,.065,.726,2.73,"oak",False,.032)
        b(6.057,-1.51-k*.745,1.16,.032,.051,.447,"bronze")
    b(3.57,0,3.087,7.1,8.17,.163,"oak")
    b(3.48,0,.009,6.914,8.06,.022,"planks")
    for x in (.33,3.82,6.765):
        b(x,0,2.934,.201,8.17,.164,"hull",False,.033)
        b(x-.062,0,2.845,.05,8.17,.02,"saffron")
    m.curved(3.08,-.16,2.974,.55,2.111,.125,.167,"chalk")
    b(3.08,-.16,2.902,.39,1.46,.029,"grid")
    for s in (-1,1):
        b(3.08,-.16+.876*s,2.902,.46,.051,.029,"saffron")
    for y0,y1 in [(-4.12,-3.54),(-2.26,-1.98),(1.86,4.12)]:
        b(.0,(y0+y1)/2,1.57,.276,y1-y0,3.15,"plaster",True)
    b(0,0,2.805,.30,7.49,.714,"plaster",True)
    b(.0,-.06,.354,.32,3.89,.708,"sea",True)
    # A sealed picture window looks over the balcony. Open passage at its right.
    m.hit(.01,-.06,1.526,.048,3.87,1.76)
    for yy in (-2.132,1.943):
        b(.174,yy,1.52,.163,.187,2.83,"hull",False,.069)
        b(.266,yy,1.52,.045,.048,2.83,"brass")
    for z in (.723,2.48):
        b(0,-.063,z,.424,4.087,.135,"walnut",False,.035)
    for y in (-3.47,-2.36):
        b(.0,y,1.24,.334,.093,2.53,"bronze",False,.021)
    # Window seat, low table, chairs and woven floor runner.
    m.curved(.473,-.086,.249,.727,3.367,.499,.11,"walnut",True)
    for j in (-1,0,1):
        b(.52,-.086+1.105*j,.534,.693,1.09,.139,"linen" if j else "sand",False,.061)
        b(.225,-.086+1.105*j,.837,.167,1.09,.484,"indigo" if j==1 else "linen",False,.077)
    b(2.71,-.02,.028,3.68,3.30,.011,"rope")
    m.table(1.408,-.34,0,1.609)
    for x,y in [(1.202,-.015),(1.578,-.82)]:
        m.cylinder(x,y,[(.809,.084),(.812,.092),(.817,.088),(.811,.071)],"porcelain")
        m.hoop(x,y,.817,.087,.002,"brass")
    for j in range(3):m.leaf((1.41,-.34,1.028),j*1.98,.073,.021,.023,"ivy")
    for y in (-.839,.154):m.chair(2.105,y,.024,1)
    shawl(m)
    m.pot(.653,1.037,.606,.105)
    # An inset galley leaves a 1.08 m clear return to the balcony door.
    b(3.632,-3.556,1.491,4.996,.896,3.007,"plaster",True)
    for x in (1.184,5.951):
        b(x,-2.884,1.493,.131,.571,2.991,"walnut",True,.048)
    galley(m,3.568,-2.809,.021,4.624,True)
    m.pot(1.191,-3.708,.031,.221)
    # Window reveals, trailing pothos and an overhead berth bookshelf.
    for sign in (-1,1):
        arc=[(.205,-.079+sign*(1.582+.397*cos(i*pi/16)),2.002+.397*sin(i*pi/16)) for i in range(9)]
        m.tube(arc,.061,"bronze")
        m.tube([(.205,-.079+sign*1.979,.731),arc[0]],.05,"bronze")
    m.strip((.205,-1.661,2.399),(.205,1.503,2.399),.061,"bronze")
    b(.792,2.988,2.133,.443,1.701,.061,"oak",False,.012)
    for i in range(11):
        b(.819,2.938+.071*i,2.321,.251,.063,.267+.046*cos(i),("sand","rose","sea","ink")[i%4],False,.006)
    m.pot(.825,2.472,2.168,.072)
    m.hanging(.811,2.746,2.176,5)
    # Reading material, postcards, cushions and a sprig of late autumn.
    for i in range(4):
        h=1.069+i*.193
        b(.543,2.936+.19*sin(i),h,.012,.231,.172,"paper")
        b(.553,2.936+.19*sin(i),h+.011,.012,.201,.119,("sea","sand","indigo","rose")[i])
    for i,yy in enumerate((-1.422,1.304)):
        pillow(m,(.451,yy,.875),(.466,.508),.134,"rose" if i==1 else "mossstone",True,.164*yy)
    m.cylinder(1.313,-.976,[(.812,.062),(.835,.071),(.89,.091),(.946,.098),(.986,.091),(1.03,.064),
                    (1.06,.043),(1.083,.039),(1.095,.044),(1.096,.038),(1.035,.035)],"porcelain",40)
    m.hoop(1.313,-.976,1.087,.041,.002,"brass")
    for k in range(11):
        a=k*2.39
        p=(1.313+.146*cos(a),-.976+.146*sin(a),1.338+.078*sin(k*3.7))
        m.strip((1.313,-.976,.997),p,.005,"bark",5)
        for j in range(3):
            m.fan(Vector(p),a+j*2.1,.093,.442+.13*j,.37*sin(a+j),("ginkgo","goldleaf","honey")[j],16)
    # Bathroom at the end of the bed, behind its own return wall.
    b(5.92,1.396,1.495,2.184,.143,3.00,"plaster",True)
    b(4.806,3.22,1.51,.199,1.652,3.06,"navy",True)
    b(4.806,1.91,2.65,.199,1.044,.716,"navy",True)
    b(6.39,3.593,.384,1.06,.627,.766,"sea",True,.053)
    m.cylinder(6.32,3.51,[(.76,.21),(.91,.26),(.94,.267),(.908,.187)],"ceramic")
    m.tube([(6.36,3.79,.788),(6.36,3.79,1.14),(6.36,3.56,1.14)],.02)
    b(6.46,3.947,1.711,.97,.055,.78,"ice",False,.03)
    b(6.46,3.913,2.172,.82,.038,.058,"milk")
    b(6.5,1.662,.65,.57,.305,1.26,"chalk",True,.066)
    m.cylinder(6.5,2.093,[(.06,.204),(.32,.223),(.475,.292),(.515,.262),(.46,.17)],"ceramic")
    m.hit(6.5,2.033,.261,.55,.556,.52)
    for i in range(8):b(5.782,2.738+i*.158,1.221,.037,.04,2.38,"fog")
    b(5.782,3.331,2.385,.056,1.305,.079,"brass")
    b(5.023,3.53,1.208,.033,.718,.022,"brass")
    m.tube([(5.21,3.83,.532),(5.21,3.83,2.255),(5.21,3.504,2.255)],.024)
    m.cylinder(5.21,3.504,[(2.204,.148),(2.255,.146),(2.266,.028)],"bronze")
    # Enclosed berth. Soft bedding profile, linen privacy drape, swivel lamp.
    m.curved(1.88,3.013,.239,2.91,1.758,.49,.099,"walnut",True)
    b(1.89,3.019,.565,2.79,1.708,.227,"linen",True,.108)
    b(.416,2.978,1.147,.231,2.038,2.246,"oak",True,.067)
    b(1.869,3.066,2.357,3.153,1.991,.226,"oak",True,.059)
    bedding(m)
    for x in (1.,1.919,2.85):
        b(x,2.101,.27,.86,.056,.315,"oak",False,.02)
        b(x,2.066,.315,.247,.029,.02,"bronze")
    m.strip((.28,2.043,2.271),(3.619,2.043,2.271),.027,"bronze")
    b(3.845,3.032,1.128,.804,1.997,2.31,"walnut",True,.036)
    for j in (0,1,2):
        b(3.85,2.022,.74+j*.499,.77,.08,.456,"oak",False,.024)
    m.tube([(.631,2.701,1.609),(.975,2.713,1.827),(1.17,2.533,1.77)],.026,"bronze")
    m.cylinder(1.17,2.533,[(1.62,.146),(1.754,.099),(1.834,.046)],"brass")
    m.cylinder(1.17,2.533,[(1.593,.103),(1.62,.115)],"ceramic")
    # Galley shelves, prints with timber frames, L-shaped ventilation trunk.
    for j,c in enumerate(["sand","sea","rose"]):
        b(1.99+.53*j,3.948,1.588,.412,.038,.531,"bronze")
        b(1.99+.53*j,3.924,1.588,.368,.018,.487,c)
        b(1.99+.53*j,3.906,1.588,.293,.016,.362,"paper")
        b(1.99+.53*j,3.895,1.63,.247,.016,.182,c)
    return m


def balcony(style):
    m=Model(56+style)
    b=m.b
    m.curved(-.709,-.752,-.131,2.014,6.203,.255,.53,"chalkstone",True)
    m.curved(-.70,-.752,.004,1.93,6.05,.043,.49,"planks")
    m.curved(-.71,-.752,-.238,1.97,6.16,.12,.525,"chalk")
    m.curved(-.69,-.753,-.289,1.57,5.67,.063,.476,"walnut")
    b(-.68,-.698,-.332,.05,2.4,.033,"lamp")
    m.hanging(-1.672,1.727,-.164,11)
    for z in (.158,.46,.83,1.068):
        p=[(-.07,-3.798,z),(-1.19,-3.798,z)]
        p+=[(-1.19-.448*sin(j*pi/14),-3.35-.448*cos(j*pi/14),z) for j in range(1,8)]
        p+=[(-1.19-.448*cos(j*pi/14),1.831+.448*sin(j*pi/14),z) for j in range(8)]
        p.append((-.07,2.279,z))
        m.tube(p,.031 if z<1 else .055,"bronze" if z<1 else "oak")
    for k in range(7):
        y=-3.34+.86*k
        m.strip((-1.633,y,.018),(-1.633,y,1.067),.037,"bronze")
    m.hit(-1.636,-.748,.545,.114,5.863,1.09)
    for t in [-3.76,2.19]:m.hit(-.792,t,.499,1.498,.14,1.)
    m.sconce(-.242,2.164,1.89)
    # Offset shutters and balcony boxes. Never place a planter across the door.
    for k in range(12):
        y=2.39+k*.137
        b(-.304,y,1.544,.113,.066,3.09,"oak" if k%4 else "walnut",False,.009,.22)
    for y in (-3.937,3.955):b(-.157,y,1.512,.213,.234,3.197,"sea",True,.068)
    m.curved(-1.615,1.294,.874,.454,1.481,.37,.08,"sea" if style==0 else "ceramic")
    for v in (.91,1.24,1.64):
        m.leafy(-1.66,v,1.046,.39,.484,n=15)
        m.fern(Vector((-1.76,v,1.117)),2.74+sin(v*4),.438)
    m.hanging(-1.868,1.278,1.06,24)
    if style:
        for i,j in enumerate((-.706,-.214,.318)):
            c=["linen","rose","cotton"][i]
            for k in range(12):
                x=-1.721+.027*cos(k*1.21)
                b(x,j+.037*k,.667+i*.075,.036,.041,.851-.147*i+.026*cos(k),c,False,.009)
        m.pot(-.743,-3.48,.05,.199)
    else:
        m.curved(-1.615,-1.514,.874,.454,1.701,.37,.08,"ceramic")
        for y in (-1.77,-1.24):m.leafy(-1.65,y,1.072,.383,.446,n=16)
        m.hanging(-1.876,-1.627,1.04,10)
        m.pot(-.581,-3.28,.05,.291)
    return m


def public(index):
    m=Model(931+index)
    b=m.b
    for s in [-1,1]:
        b(4.697,s*4.097,1.55,9.46,.206,3.11,"plaster",True)
        b(4.701,s*3.947,.188,9.46,.107,.371,"walnut")
        b(-.054,3.842*s,1.51,.202,.488,3.168,"sea",True,.046)
        b(0,2.32*s,.424,.271,2.653,.88,"plaster",True)
        m.hit(0,2.32*s,1.699,.114,2.651,1.627)
        b(0,2.32*s,.919,.464,2.657,.109,"oak",False,.033)
        for y in [1.055,2.451]:
            b(.011,y*s,1.292,.292 if y<2 else .124,.139 if y<2 else .077,2.62,"bronze",True)
        m.sconce(-.22,s*1.193,1.91)
        for k in range(4):b(-.197,(3.31+.088*k)*s,1.615,.128,.036,3.163,"oak")
    b(.0,0,2.88,.316,8.143,.634,"plaster",True,.039)
    b(-.051,0,2.474,.305,7.71,.141,"sea",False,.032)
    b(9.495,0,1.53,.21,8.17,3.1,"walnut",True)
    if index:b(4.672,0,.009,9.26,8.17,.017,"planks")
    else:
        for s in [-1,1]:
            b(4.672,s*2.64,.009,9.26,2.875,.017,"planks")
            b(5.16,s*1.235,.362,6.79,.083,.702,"sea",True,.023)
            for j in range(7):b(1.805+j*1.121,s*1.235,.535,.059,.061,1.066,"bronze")
            m.strip((1.792,s*1.235,1.076),(8.539,s*1.235,1.076),.043,"oak")
        b(8.546,0,.436,.082,2.41,.87,"sea",True)
        b(8.546,0,1.042,.09,2.47,.113,"oak")
    b(4.666,0,3.095,9.243,8.06,.129,"oak")
    for X in (1.786,5.076,8.25):
        b(X,0,2.958,.179,8.1,.16,"hull",False,.02)
        for s in (-1,1):
            m.strip((X,s*2.07,2.948),(X,s*2.07,2.49),.028,"bronze")
            m.cylinder(X,s*2.07,[(2.48,.107),(2.316,.28),(2.291,.267)],"brass",20)
            m.cylinder(X,s*2.07,[(2.313,.226),(2.251,.205)],"lamp",16)
    if index in (0,4):
        # Windowed railway waiting room and a quiet room with long benches.
        for x in ((2.1,4.31,6.63) if index else (4.31,6.63)):
            for s in (-1,1):
                m.curved(x,s*2.4,.27,.788,2.55,.536,.126,"sea",True)
                for k in range(3):b(x,s*2.4+(k-1)*.793,.547,.746,.761,.136,"indigo" if index==0 else "linen",False,.05)
                b(x+.34,s*2.404,.821,.139,2.514,.636,"oak",False,.055)
        m.arch(9.36,0,1.629,.098,5.413,2.014,.351,"sea")
        m.arch(9.278,0,1.629,.139,4.901,1.569,.304,"plaster")
        for j in range(3):
            b(9.196,0,1.391+j*.216,.057,3.7,.064,["saffron","clay","kelp"][j])
            for i in range(7):m.strip((9.17,(i-3)*.536,1.391+j*.216),(9.132,(i-3)*.536,1.391+j*.216),.059,"ink")
    if index in (1,3):
        if index==1:galley(m,4.635,-3.66,.007,6.588)
        for x in (2.196,5.147):
            for y in [-1.53,1.65]:
                m.table(x,y,.024)
                for s in [-1,1]:m.chair(x+s*.812,y,.024,s)
        for j in range(4):
            z=.59+j*.567
            b(8.954,0,z,.588,7.14,.085,"oak",True)
            for k in (-1,0,1):
                if index==3:m.books(8.92,k*2.18,z+.05,2.14)
                else:
                    for i in range(6):
                        x=8.945;y=k*2.14+(i-2.5)*.32
                        m.cylinder(x,y,[(z+.05,.099),(z+.223,.144),(z+.235,.129)],"linen" if i%2==0 else "sea",12)
    if index in (2,5):
        for s in [-1,1]:
            if index==5:
                m.curved(5.7,2.167*s,.37,3.25,1.474,.746,.23,"sea",True)
                b(5.7,2.167*s,.769,3.19,1.411,.216,"linen",False,.105)
                b(6.91,2.167*s,.931,.61,1.31,.172,"paper",False,.078)
                m.arch(8.503,2.26*s,1.641,.086,1.47,.953,.134,"basalt")
                m.arch(8.432,2.26*s,1.641,.111,1.33,.816,.09,"screen")
            else:
                m.curved(5.1,s*2.377,.443,5.719,1.134,.835,.177,"sea",True)
                for i in range(11):
                    m.pot(5.1+(i-5)*.491,s*2.377,.862,.159)
                b(5.1,s*2.377,2.019,5.616,.377,.089,"milk",False,.035)
    for y in [-2.939,2.844]:
        m.pot(.813,y,.0,.293)
    return m


def frontdoor():
    m=Model()
    m.b(0,0,1.202,.109,1.827,2.395,"sea",True,.037)
    for s in (-1,1):
        m.arch(s*.058,0,1.237,.07,1.636,2.158,.196,"oak")
        m.arch(s*.097,-.629,1.202,.034,.168,.733,.074,"bronze")
        m.strip((s*.134,-.64,.95),(s*.134,-.64,1.47),.03,"brass")
        m.arch(s*.097,.487,1.462,.043,.226,.849,.099,"hull")
        m.arch(s*.134,.487,1.462,.039,.118,.74,.055,"grid")
    return m


def platform():
    m=Model(955)
    b=m.b
    # Datum is the platform. The surface stair and the pressurised street
    # floor have matching apertures. Conduits stay under the canal.
    b(11.92,0,-.104,22.72,58.8,.202,"service",True)
    b(.62,0,1.978,.214,58.8,4.11,"hull",True)
    for a,c in [(-29.4,layout.cross-layout.link_half),(layout.cross+layout.link_half,29.4)]:
        b(23.174,(a+c)/2,1.978,.214,c-a,4.11,"hull",True)
    for y in (-29.34,29.34):
        if y<0:b(11.89,y,1.949,22.56,.174,4.1,"hull",True)
        else:
            b(8.028,y,1.949,14.8,.174,4.1,"hull",True)
            b(21.37,y,1.949,3.77,.174,4.1,"hull",True)
        b(11.95,y*.995,1.566,3.72,.198,3.11,"sea")
        b(11.95,y*.99,1.402,3.24,.17,2.77,"navy")
        b(11.95,y*.985,1.421,.063,.062,2.81,"bronze")
        for x in (10.5,13.45):b(x,y*.984,1.515,.043,.145,2.39,"glow")
    for j in range(24):
        x=14.8+(j+.5)*.28
        z=4.2-(j+1)*.175
        b(x,-25.2,z-.117,.281,2.39,.226,"sea",True)
        b(x,-25.2,z-.012,.288,2.32,.024,"fog")
        b(x-.12,-25.2,z+.002,.056,2.3,.015,"saffron")
        if j%3==0:b(x+.145,-25.2,z-.093,.017,2.23,.022,"milk")
    for y in (-26.38,-24.02):
        m.beam((14.82,y,3.975),(21.47,y,-.19),.158,.21,"hull")
        for j in range(13):
            b(14.8+j*.56,y,4.516-.35*j,.074,.094,1.354,"hull",True)
        m.strip((14.79,y,5.15),(21.47,y,.952),.049,"oak")
        m.strip((14.79,y,4.74),(21.47,y,.543),.028,"brass")
    for i in range(7):
        y=(i-3)*8.4
        if i:
            b(11.87,y,3.708,22.384,8.396,.146,"navy")
        else:
            for x,w in ((7.76,13.83),(22.26,1.17)):
                b(x,y,3.708,w,8.396,.146,"navy")
        for x in (4.29,12.06,20.68):
            if (not i and x>18) or (i==2 and x==12.06):continue
            b(x,y,3.57,.428,6.71,.17,"hull")
            b(x,y,3.47,.172,6.362,.046,"milk")
        b(8.176,y,1.793,.454,.364,3.67,"sea",True,.037)
        b(8.209,y,1.875,.483,.389,.176,"saffron")
        b(8.439,y,2.565,.074,.227,.738,"milk")
        if i>1:
            b(14.98,y,.015,.114,8.39,.035,"saffron")
            b(15.161,y,.013,.048,8.39,.028,"bronze")
        # The rails are terminated separately at the buffer.
        for k in range(4):
            z=.48+.68*k
            b(1.312,y,z,1.156,8.394,.123,"fog",True)
            b(1.929,y,z+.21,.123,8.371,.399,"basalt")
            for j in range(4):
                x=1.062+j*.222
                m.strip((x,y-4.2,z+.173),(x,y+4.2,z+.173),.090,"copper" if (j+k)%3 else "clay",8)
        if i==1:continue
        for j in (0,1):
            x=6.168+j*1.035
            t=y-4.2
            for z,r in ((.83,.466),(1.78,.329)):
                m.strip((x,t,z),(x,t+8.4,z),r,"sea" if j else "hull",18)
                for k in range(3):
                    v=t+k*2.8
                    m.strip((x,v,z),(x,v+.146,z),r+.063,"bronze" if k else "fog",20)
                    for a in range(8):
                        xx=x+(r+.031)*cos(a*pi/4);zz=z+(r+.031)*sin(a*pi/4)
                        m.strip((xx,v-.019,zz),(xx,v+.164,zz),.026,"brass",6)
            b(x,y+.218,.259,.62,.213,.51,"saffron")
        m.hit(6.692,y,1.028,2.083,8.4,2.077)
    for x in (6.168,7.203):
        for z,r in ((.83,.466),(1.78,.329)):
            m.tube([(x,-21.,z),(x,-20.11,z),(x,-20.11,2.82),(x,-13.48,2.82),(x,-13.48,z),(x,-12.6,z)],r,"sea",16)
    transit.track_end(m)
    return m


def coach():
    return transit.car(Model(144))


def threshold():
    # Portal uses a centred pivot at X=6.9 and can be turned at the far end.
    m=Model()
    b=m.b
    for s in (-1,1):
        b(s*4.693,0,6.55,2.103,.77,13.11,"sea",True,.084)
        b(s*4.68,0,2.17,1.68,1.,4.37,"chalkstone",True,.061)
        b(s*4.61,0,1.08,1.87,1.113,.19,"bronze",False,.022)
        for j in range(7):
            b(s*(4.023+j*.214),0,8.37,.127,.97,7.43,"walnut")
        b(s*3.762,0,2.056,.235,1.08,4.31,"hull",True)
        for dy in (-.556,.556):
            b(s*3.79,dy,2.113,.088,.045,2.676,"lamp")
            b(s*4.757,dy,2.901,.79,.077,.346,"saffron")
        m.beam((s*3.652,0,2.968),(s*2.872,0,3.814),.831,.241,"bronze")
    b(0,0,8.186,7.418,.784,8.931,"hull",True)
    for i in range(7):
        for s in (-1,1):
            b(0,s*.445,5.143+i*.986,7.283,.148,.931,"sea" if i%3 else "oak",False,.065)
            b(0,s*.541,5.285+i*.986,6.799,.052,.037,"brass")
    for i in range(14):
        b(-3.245+i*.501,0,8.137,.069,1.144,6.45,"bronze")
    b(0,0,4.156,8.66,1.159,.908,"plaster",False,.089)
    b(0,0,3.671,6.944,1.263,.138,"sea")
    b(0,0,3.586,6.445,.431,.05,"milk")
    return m


if __name__=="__main__":
    layout.check()
    layout.line_check()
    publish(dict(Paving=paving,Walk=street,Canal=canal,Rib=rib,Bench=bench,Flowers=lambda:plant_border(Model(379)),
                 Tree=lambda:grow_tree(Model(),469,1),Crown=lambda:grow_tree(Model(),1753,-1)))
    publish(dict(Stairs=stairs,Home=home,Door=frontdoor,
                 Balcony=lambda:balcony(0),Laundry=lambda:balcony(1)))
    publish({title:lambda i=i:public(i) for i,title in enumerate(("Hall","Kitchen","Nursery","Library","Lounge","Clinic"))})
    publish(dict(Wayside=lambda:transit.wayside(Model(956)),Shutter=lambda:transit.shutter(Model()),
                 Screen=lambda:transit.screen(Model()),Bore=lambda:transit.bore(Model()),EndStop=lambda:transit.end_stop(Model())))
    publish(dict(Platform=platform,Coach=coach,Gate=threshold,Commons=lambda:transit.commons(Model(241)),
                 Exchange=lambda:transit.exchange(Model(242)),
                 GardenGate=lambda:transit.garden_gate(Model(242))))
