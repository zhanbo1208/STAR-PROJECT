"""Fitted covers of the Meridian launch. Frame in metres, port positive Y.
All feet are sampled from the actual PressureShell plating or the installed
wing. The load-bearing covers are separate editable parts of CrewFuselage.
"""
import math
from math import pi, sin, cos
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from PressureShell import sample

IVORY='M_Hull_Paint'
ENAMEL='M_Weathered_DorsalPlate'
GRAPHITE='M_Hull_Trim'
BOOT='M_Shoe_Rubber'
KEY='M_Metal_Bare'
FRAME='M_Cockpit_FrameMatte'
OXIDE='M_Bell_Oxide'
NICKEL='M_Metal_Polished'
ACCENT='M_Hull_Accent'

def ramp(t):
    t=max(0.,min(t,1.))
    return t*t*(3.-2.*t)

def span(lo,hi,n):
    return [lo+(hi-lo)*i/n for i in range(n+1)]

def surface_tree(obs):
    vertices=[];faces=[]
    for ob in obs:
        data=ob.data
        n=len(vertices)
        vertices.extend(ob.matrix_world@v.co for v in data.vertices)
        data.calc_loop_triangles()
        faces.extend(tuple(n+j for j in f.vertices) for f in data.loop_triangles)
    return BVHTree.FromPolygons(vertices,faces,all_triangles=True)

class Fitter:
    def __init__(self,kit,parts,pressure,rivets,foil):
        self.k,self.parts,self.pressure,self.fast,self.foil=kit,parts,pressure,rivets,foil
        bpy.context.view_layer.update()
        self.tree=surface_tree(pressure.plating)
        self.airfoil=surface_tree([o for o in parts if 'skinned panel' in o.name or 'Continuous wing torsion' in o.name])
        self.parts_before=len(parts)
        self.checks=[]

    def deck(self,x,y):
        hit,n,_,_=self.tree.ray_cast((x,abs(y),4.),(0.,0.,-1.),5.3)
        if hit is None or n.z<=.01:return -4.
        return hit.z

    def append(self,ob):
        self.parts.append(ob)
        return ob

    def panel(self,label,us,vs,point,material,rim=FRAME,direction=1,bevel=.009):
        # Closed pressing. The two returns lap an independently modelled
        # weather seal. Explicit diagonals keep the mirrored halves identical.
        rows,cols=len(us),len(vs)
        n=rows*cols
        sample_points=[point(u,v) for u in us for v in vs]
        points=[]
        for k,(x,y,z,depth) in enumerate(sample_points):
            i,j=divmod(k,cols)
            assert depth>.002
            points.append(Vector((x,y,z-direction*(bevel if i in (0,rows-1) or j in (0,cols-1) else 0.))))
        points.extend(Vector((x,y,z-direction*depth)) for x,y,z,depth in sample_points)
        faces=[];indices=[]
        flip=(points[1]-points[0]).cross(points[cols]-points[0]).z*direction<0
        def add(face,slot):
            a,b,c,d=face
            if flip:b,d=d,b
            faces.extend([(a,b,c),(c,d,a)])
            indices.extend([slot,slot])
        for i in range(rows-1):
            for j in range(cols-1):
                a=i*cols+j;b=a+1;c=b+cols;d=a+cols
                add((a,b,c,d),0)
                add((a+n,d+n,c+n,b+n),1)
        loop=list(range(cols))+list(range(cols*2-1,n,cols))+list(range(n-2,n-cols-1,-1))+list(range(n-cols*2,0,-cols))
        for a,b in zip(loop,loop[1:]+loop[:1]):
            add((a,n+a,n+b,b),1)
        ob=self.k.mesh(label,points,faces,[material,rim] if material!=rim else [material],
                       indices if material!=rim else None,wear=.18,smooth=48)
        self.append(ob)
        return ob

    def beam(self,label,a,b,w,d,mat,r=.003):
        self.append(self.k.beam(label,a,b,w,d,mat,r))

    def stud(self,p,axis,length=.009,r=.017,mat=KEY):
        v=Vector(axis).normalized()
        self.append(self.k.tube('Captive quarter-turn lock',Vector(p)-v*.007,Vector(p)+v*length,r,mat,sides=8))


    def saddle(self,side):
        # The forward tang follows the leading spar. The after end sweeps out
        # round the flap jack and steps down into the upper torsion box.
        def seat(f,u):
            inner=1.196+.164*f+.047*sin(f*pi)
            outer=2.027+.511*f+.223*sin(pi*f)
            y=inner+u*(outer-inner)
            a=self.foil(inner,f,1,1)
            h0=self.deck(a.x,inner)
            b=self.foil(outer,f,1,1)
            h1=b.z+.006
            p=self.foil(y,f,1,1)
            hull=self.deck(p.x,y)
            # The port triangulation defines both halves. Do not interpolate
            # through a gap in the original segmented wing skins.
            w=self.airfoil.ray_cast((p.x,y,4.),(0.,0.,-1.),4.)[0]
            h=max(hull,w.z if w else p.z,p.z if y>=1.38 else -4.)
            assert h0>0 and h>0,(f,u,p,h0,h1,h)
            tangent=(h1-h0)*u+h0
            buckle=sin(pi*u)*(.144+.093*sin(f*pi))
            fair=tangent+buckle
            taper=ramp((f-.03)/.18)*ramp((.981-f)/.173)
            reach=max(.0,fair-h)*(.42+.58*taper)
            return p.x,side*y,h,reach
        def base(f,u):
            x,y,h,r=seat(f,u)
            return x,y,h+r+.027,r+.093
        self.panel('Sealed root casting',span(.036,.956,20),span(0.,1.,10),base,GRAPHITE,BOOT,bevel=.008)
        for i,(first,last,material) in enumerate(((.051,.251,ENAMEL),(.278,.698,IVORY),(.72,.933,ENAMEL))):
            def skin(f,u):
                x,y,h,r=seat(f,u)
                amount=.066+.032*sin(u*pi)*sin((f-first)*pi/(last-first))
                return x,y,h+r+amount,amount+.017
            fs=[first]+span(first+.012,last-.012,(5,9,5)[i])+[last]
            us=[.046]+span(.068,.916,8)+[.943]
            self.panel(('Spar end cap','Compound wing fillet','Actuator inspection cover')[i],fs,us,skin,material,KEY,bevel=.019)
            for f in (first+.036,last-.036):
                for u in (.125,.833):
                    p=Vector(skin(f,u)[:3])
                    dl=Vector(skin(f+.003,u)[:3])-p
                    du=Vector(skin(f,u+.006)[:3])-p
                    n=du.cross(dl).normalized()
                    if n.z<0:n=-n
                    self.stud(p,n,.008,.019,GRAPHITE)
                    self.fast.add(p+.0092*n,n,.012)
            if i==1:
                # Flush slotted lift grips face the mechanics on the aft step.
                for f in (.394,.552):
                    p=Vector(skin(f,.722)[:3])
                    q=Vector(skin(f,.882)[:3])
                    self.beam('Root grip recess',p,q,.071,.044,FRAME,.009)
                    self.beam('Folded grip',p+Vector((0,0,.024)),q+Vector((0,0,.024)),.027,.017,KEY)
        # Low, broad keeper above the leading spar. Below it the same spar
        # has exposed inspection saddles, leaving the heat matrix open.
        for a,b in ((2.681,2.765),(4.733,4.811),(7.177,7.258)):
            def strap(y,f):
                p=self.foil(y,f,side,1)
                return p.x,p.y,p.z+.021,.062
            self.panel('Span joint keeper',span(a,b,3),span(.159,.649,6),strap,ENAMEL,KEY,bevel=.008)
        for f,g in ((.174,.299),(.524,.655)):
            def lug(y,u):
                p=self.foil(y,u,side,-1)
                return p.x,p.y,p.z-.050,.126
            self.panel('Underwing inspection saddle',span(1.586,2.228,7),span(f,g,5),lug,ENAMEL,OXIDE,-1,.026)
            for y in (1.814,2.096):
                self.stud(lug(y,.5*(f+g))[:3],(0.,0.,-1.),.012,.029,KEY)


    def hatch(self,name,x0,x1,y0,y1,mat,side=1,rise=.069,taper=0.):
        # Planform has relieved corners, pressed perimeter and a compression
        # gasket that follows the surveyed roof rather than a tangent plane.
        def seat(u,v,h):
            inset=max(0.,.072-min(v,1.-v))*(y1-y0)*.84
            x=x0+inset+(x1-x0-2*inset)*u
            y=(y0+(y1-y0)*v)*(1.-u*taper)
            z=self.deck(x,y)
            if z<0:raise ValueError((name,x,y,z))
            return x,side*y,z+h,h+.024
        self.panel(name+' seating ring',span(0.,1.,9),[0.,.082,.26,.52,.743,.926,1.],
                   lambda u,v:seat(u,v,.027),BOOT,BOOT,bevel=.009)
        def cover(u,v):
            return seat(u,v,rise+.018*sin(pi*u)*sin(pi*v))
        self.panel(name,[.035]+span(.063,.937,8)+[.965],[.051,.089,.33,.56,.731,.91,.949],
                   cover,mat,KEY,bevel=.016)
        for u in (.12,.88):
            for v in (.147,.853):
                p=Vector(cover(u,v)[:3])
                self.stud(p,(0.,0.,1.),.007,.019,GRAPHITE)
                self.fast.add(p+Vector((0,0,.008)),(0.,0.,1.),.013)
        for v in (.289,.711):
            a,b=[Vector(cover(.056,v+d)[:3]) for d in (-.079,.079)]
            self.append(self.k.tube('Cover hinge',a,b,.026,KEY,sides=12))
            p,q=[Vector(cover(u,v)[:3]) for u in (.056,.157)]
            self.beam('Hinge leaf',p,q,.078,.022,KEY)
        a,b=[Vector(cover(.823,v)[:3]) for v in (.378,.622)]
        self.beam('Lifting pocket',a,b,.081,.033,FRAME,.008)
        self.beam('Spring loaded handle',a+Vector((0,0,.017)),b+Vector((0,0,.017)),.028,.014,KEY)
        return cover

    def spine(self):
        self.hatch('Spine manifold cover',-5.803,-4.739,-.185,.185,ENAMEL,rise=.061)
        self.hatch('Dorsal coupler',-4.698,-2.597,-.175,.175,IVORY,rise=.055)
        for side in (-1,1):
            self.hatch('Forward equipment cover',1.628,2.802,.087,1.157,
                       ENAMEL if side==-1 else IVORY,side,rise=.072,taper=.169)
            self.hatch('Heat exchanger bypass cover',-3.363,-2.473,.983,1.396,ENAMEL,side,rise=.053)
            # Flat bars spanning a curved roof disappear into the crown. Roll
            # both ends of each louvre onto the measured strip at the same x.
            def duct(x,t,h):
                w=sample(self.pressure.stations,x)[0]
                y=.227+(min(.902,w*.502)-.227)*t
                z=self.deck(x,y)
                assert z>1.
                return x,side*y,z+h,h+.016
            for x in (-5.61,-4.87,-4.13,-3.39):
                self.panel('Exchanger pan',span(x-.066,x+.602,5),span(-.065,1.061,5),
                           lambda xx,t:duct(xx,t,.030),FRAME,GRAPHITE,bevel=.007)
                for dx in (-.068,.604):
                    row=[Vector(duct(x+dx,t,.053)[:3]) for t in span(-.071,1.064,4)]
                    for a,b in zip(row,row[1:]):self.beam('Heat exchanger frame',a,b,.062,.075,ENAMEL,.009)
                for t in (-.026,1.024):
                    self.beam('Plenum seat',duct(x-.076,t,.058)[:3],duct(x+.606,t,.058)[:3],.068,.082,KEY,.009)
                for j in range(8):
                    xx=x-.011+j*.073
                    def louvre(u,v):
                        p=duct(xx+.054*u+.021*v,v,.041+u*.043)
                        return (*p[:3],.016)
                    self.panel('Rolled heat exchanger blade',[0.,1.],span(.003,.997,4),
                               louvre,OXIDE,KEY,bevel=0.)
            for j,(a,b) in enumerate(zip(self.pressure.crown,self.pressure.crown[1:])):
                foot=lambda p:Vector((p[0],side*p[1]*.987,p[2]+.05))
                p,q=foot(a),foot(b)
                self.beam('Cupola boot',p,q,.078,.081,BOOT,.013)
                p.y+=side*.049;q.y+=side*.049
                self.beam('Cupola clincher',p,q,.041,.057,KEY,.007)
                for f in (.22,.77):
                    axis=Vector((0.,side,.18)).normalized()
                    self.fast.add(p.lerp(q,f)+axis*.021,axis,.011)
        # A white optical access hatch fills the opaque section of the roof.
        # It stops before the two glazed forward bays.
        crown=self.pressure.crown
        def roof(x,u,h):
            w,base,top=sample(crown,x)
            return x,u*w,top+.018*(1.-abs(u)/.52)+h,h+.013
        xs=[-1.456,-1.389,-1.186,-.86,-.58,-.32,-.16,.069,.184,.249]
        self.panel('Overhead lens service seal',xs,[-.465,-.239,0.,.239,.465],
                   lambda x,u:roof(x,u,.016),GRAPHITE,BOOT,bevel=.005)
        self.panel('Overhead lens shutter',xs[1:-1],[-.412,-.377,-.178,0.,.178,.377,.412],
                   lambda x,u:roof(x,u,.038),ENAMEL,KEY,bevel=.012)
        for x in (-1.266,-.192):
            for y in (-.292,.292):
                self.stud(roof(x,y,.039)[:3],(0,0,1),.006,.022,FRAME)
        for side in (-1,1):
            # Bottom cove of the quarter panes. Frame stays outside the
            # original sight line and the rollover bow remains continuous.
            stations=sorted(set([p[0] for p in self.pressure.lower+self.pressure.upper if p[0]>=self.pressure.glass_x[0]]))
            for x0,x1 in zip(stations,stations[1:]):
                if x0>=4.414:continue
                a,b=[self.pressure.glass(x,side)[0] for x in (x0,x1)]
                s=Vector((0.,side*.053,-.038))
                self.beam('Pilot side window gasket',a+s,b+s,.069,.082,BOOT,.008)
                s+=Vector((0.,side*.027,-.018))
                self.beam('Lower packing retainer',a+s,b+s,.044,.026,KEY,.005)
        brow=Vector((.53,0,.85)).normalized()
        for t in (0.,1.):
            for u in (-.91,-.54,-.18,.18,.54,.91):
                a=self.pressure.front_point(t,u)
                self.fast.add(a+brow*.028,brow,.012)


    def probe(self,side):
        # The removable cheek sits between the sill knee and the first
        # transverse nose joint. Fit each row to the rolled skin itself.
        axis=Vector((0.,side,0.))
        def seat(x,z,h):
            p,n,_,_=self.tree.ray_cast((x,side*2.,z),-axis,2.)
            assert p is not None and abs(n.y)>.40
            return p+axis*h
        cx,cz=6.238,.405
        for name,lx,lz,depth,mat in (("Probe surround",.162,.096,.007,BOOT),
                ("Eddy shield",.153,.087,.013,KEY),("Probe cover",.145,.079,.022,ENAMEL)):
            rings=[]
            for t in (-1.,-.974,-.896,-.813,-.41,0.,.41,.813,.896,.974,1.):
                x=cx+lx*t
                rh=lz-.024*(max(0.,abs(t)-.818)/.182)**2
                row=[]
                for z in (-rh,-rh+.009,-rh*.4,0.,rh*.4,rh-.009,rh):
                    c=.004 if abs(z)>rh-.001 or abs(t)>.999 else 0.
                    row.append(seat(x,cz+z,depth-c))
                for z in (rh,rh-.009,rh*.4,0.,-rh*.4,-rh+.009,-rh):
                    row.append(seat(x,cz+z,-.007))
                rings.append(row)
            self.append(self.k.loft(name,rings,[mat,GRAPHITE],lambda i,j:1 if j in (6,13) else 0,smooth=42))
        for x in (cx-.11,cx+.11):
            p=seat(x,cz,.022)
            n=(seat(x,cz+.007,0.)-seat(x,cz-.007,0.)).cross(
                seat(x+.007,cz,0.)-seat(x-.007,cz,0.)).normalized()*side
            self.stud(p,n,.004,.022,FRAME)
            self.stud(p+n*.004,n,.003,.016,KEY)
            t=Vector((cos(.58),side*-.24,sin(.58)))*.011
            self.beam('Captive slot',p+n*.007-t,p+n*.007+t,.003,.002,FRAME,.0007)
        for dx in (-.064,.031):
            a,b=[seat(cx+u,cz+.074,.024) for u in (dx,dx+.039)]
            d=(b-a).normalized()*.012
            self.append(self.k.tube('Cheek hinge',a,b,.008,GRAPHITE,sides=14))
            self.append(self.k.tube('Cheek hinge pin',a-d,b+d,.0045,KEY,sides=12))
        # The little sill caps wrap the A-pillar shoe, under the sight line.
        c=self.pressure.front_point(1.,side)
        n=Vector((.53,0.,.85)).normalized()
        u=Vector((.85,0.,-.53)).normalized()
        for depth,run,width,finish in ((.017,.073,.063,BOOT),(.033,.063,.055,IVORY)):
            rings=[]
            for d,f in ((-.082,.54),(-.06,.89),(-.031,1.),(.017,1.),(.046,.928),(.057,.74)):
                p=c+(u+axis*.16)*(d*run/.073)
                rings.append([p+axis*(width*f*s)+n*h for s,h in
                    ((-.83,-.039),(.83,-.039),(1.,-.024),(1.,depth-.01),(.81,depth),(-.85,depth),(-1.,depth-.008),(-1.,-.023))])
            self.append(self.k.loft("Sill cleat",rings,[finish],smooth=40))
        for y in (-.026,.026):
            self.stud(c+axis*y+n*.033,n,.005,.009,KEY)

    def collar(self,side):
        cy=.782*side
        def axis(theta):
            return Vector((0.,cos(theta)/1.30,sin(theta)/1.5)).normalized()
        def at(x,r,t):
            return Vector((x,cy+1.30*r*cos(t),.67+1.50*r*sin(t)))
        def ring(name,rows,mats):
            # Sections run forward on the outside and return inside the enamel
            # cowling. The two bleed lines pass aft of both retainers.
            k=48
            points=[at(x,r,i*math.tau/k) for x,r,finish in rows for i in range(k)]
            faces=[];assign=[]
            for j,(x,r,finish) in enumerate(rows):
                nextj=(j+1)%len(rows)
                for i in range(k):
                    a,b=j*k+i,j*k+(i+1)%k
                    c,d=nextj*k+(i+1)%k,nextj*k+i
                    faces.append((a,b,c,d))
                    assign.append(finish)
            self.append(self.k.mesh(name,points,faces,mats,assign,.24,44))
        ring('Annular engine bearer',[(-6.568,.438,0),(-6.568,.475,0),(-6.548,.488,1),
             (-6.374,.502,0),(-6.345,.495,0),(-6.329,.472,0),(-6.329,.439,0)],[OXIDE,KEY])
        ring('Fire seal',[(-6.367,.462,0),(-6.358,.495,0),(-6.296,.507,0),
             (-6.263,.484,0),(-6.267,.462,0)],[GRAPHITE])
        ring('Split cowl leading flange',[(-6.318,.472,0),(-6.303,.506,0),(-6.256,.529,1),
             (-6.166,.528,1),(-6.135,.517,0),(-6.136,.461,0)],[KEY,ENAMEL])
        for i in range(12):
            t=(i+.5)*math.tau/12.
            n=axis(t)
            if cos(t)*side<-.77:continue
            a,b=at(-6.554,.478,t),at(-6.381,.498,t)
            if i%3==1:
                self.beam('Anti-rotation dog',a,b,.088,.087,OXIDE,.014)
                self.stud((a+b)*.5+n*.039,n,.009,.031,KEY)
            else:
                self.stud((a+b)*.5+n*.007,n,.013,.027,OXIDE)
        for x in (-6.441,-6.216):
            for t in (.226,pi-.226):
                if cos(t)*side<0:continue
                p=at(x,.502 if x< -6.3 else .525,t)
                self.stud(p,axis(t),.019,.046,GRAPHITE)
                self.stud(p+axis(t)*.018,axis(t),.006,.031,NICKEL)

    def make(self,blockout=False):
        for side in (-1,1):self.saddle(side)
        if not blockout:
            self.spine()
            for side in (-1,1):
                self.collar(side)
                self.probe(side)
        print('Fitted pressure covers',len(self.parts)-self.parts_before,flush=True)
