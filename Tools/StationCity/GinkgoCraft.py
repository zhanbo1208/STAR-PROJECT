"""Curved joinery, upholstery and planting for the A22 Blender kit."""
from math import cos, sin, pi, tau, exp, tanh
from mathutils import Vector
from random import Random
import Blocks as B

UP = Vector((0, 0, 1))


class Craft:
    def uv_face(self, indices, kind, tex, uv=None):
        # A single continuous grain across all the swept sections of a trunk,
        # a curtain or a leaf. UV0 also carries the blade's midrib coordinates.
        self.face(indices,kind,True)
        self.metric[-1]=[(u,v) for u,v in tex]
        if uv:
            i=B.finishes.index(kind)
            self.uvs[-1]=[((i%8+.08+.84*u)/8,1-(i//8+.08+.84*v)/4) for u,v in uv]

    def patch(self,nx,ny,shape,kind,length,width):
        base=len(self.vertices)
        for j in range(ny+1):
            for i in range(nx+1):
                self.vertices.append(shape(i/nx,j/ny))
        for j in range(ny):
            for i in range(nx):
                q=base+j*(nx+1)+i
                tex=[(x*length/nx,y*width/ny) for x,y in ((i,j),(i+1,j),(i+1,j+1),(i,j+1))]
                self.uv_face([q,q+1,q+nx+2,q+nx+1],kind,tex)

    def box(self,center,size,finish,bevel=.035,axes=None):
        # Leave narrow hardware on its cheap profile. Add true fillets to
        # objects that can fill the player's field of view.
        if bevel<.018 or min(size)<.044:
            return super().box(center,size,finish,bevel,axes)
        a,b,h=[t*.5 for t in size]
        soft=finish in ("cotton","sand","linen","quilt","indigo","rose","mossstone")
        rad=min(bevel,.89*min(a,b,h))
        count=5 if soft else 3
        sides=[]
        for k in range(-count,count+1):
            if k==0: continue
            ang=(abs(k)-1)*pi/2/(count-1)
            r=rad*(.035+.965*cos(ang))
            z=(h-rad+rad*sin(ang))*(1 if k>0 else -1)
            ring=[]
            for j,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
                for i in range(count+1):
                    theta=pi*.5*(j+i/count)
                    v=Vector((sx*(a-rad)+r*cos(theta),sy*(b-rad)+r*sin(theta),z))
                    ring.append(Vector(center)+(axes@v if axes else v))
            sides.append(ring)
        self.rings(sides,finish,True)

    def cylinder(self,x,y,profile,finish,sides=20):
        if not self.vegetation and max(w for _,w in profile)>.036:
            sides=max(sides,32 if finish in ("ceramic","brass","lamp","cotton","lemon","saffron") else 24)
        super().cylinder(x,y,profile,finish,sides)

    def bark(self,path,radii,segments=14,steps=4):
        # Catmull-Rom centre line with a parallel transported cross section.
        # Continuous UVs keep the grooves parallel to the grain around bends.
        nodes=list(map(Vector,path))
        points=[]
        for i in range(len(nodes)-1):
            a,b,c,d=nodes[max(0,i-1)],nodes[i],nodes[i+1],nodes[min(i+2,len(nodes)-1)]
            for k in range(steps):
                u=k/steps
                p=.5*(2*b+(c-a)*u+(2*a-5*b+4*c-d)*u*u+(-a+3*b-3*c+d)*u*u*u)
                points.append((p,radii[i]*(1-u)+radii[i+1]*u))
        points.append((nodes[-1],radii[-1]))
        tangent=(points[1][0]-points[0][0]).normalized()
        axis=tangent.orthogonal().normalized()
        offset=self.r.random()
        dist=self.r.uniform(0,2.)
        perimeter=tau*radii[0]
        for i,(p,r) in enumerate(points):
            t=(points[min(len(points)-1,i+1)][0]-points[max(0,i-1)][0]).normalized()
            axis=(axis-t*t.dot(axis)).normalized()
            side=t.cross(axis)
            q=len(self.vertices)
            for j in range(segments):
                a=tau*j/segments
                w=r*(1.+.048*sin(5*a+dist*1.2)+.055*cos(a*3.-dist*.74)+.032*sin(a*9.+dist*.6))
                self.vertices.append(p+(axis*cos(a)+side*sin(a))*w)
            if not i:
                self.face(list(reversed(range(q,q+segments))),"bark")
                continue
            prev=dist
            dist+=(p-points[i-1][0]).length
            for j in range(segments):
                v=q+j
                k=q+(j+1)%segments
                x=offset+perimeter*j/segments
                w=perimeter/segments
                self.uv_face([v-segments,k-segments,k,v],"bark",
                             [(x,prev),(x+w,prev),(x+w,dist),(x,dist)])
        self.face(list(range(q,q+segments)),"bark")
        return [p for p,r in points]

    def fan(self,p,a,length,tilt,roll,col,n=10):
        # Fan blades gather on a narrow stem, then split into two ruffled lobes.
        forward=Vector((cos(a)*cos(tilt),sin(a)*cos(tilt),sin(tilt)))
        ax=Vector((-sin(a),cos(a),0))
        cross=ax*cos(roll)+forward.cross(ax)*sin(roll)
        face=forward.cross(cross)
        q=len(self.vertices)
        self.vertices.extend([p,p+forward*length*.308+cross*length*.037,p+forward*length*.308-cross*length*.037])
        # Keep the stem and centre wedge wound in the same direction as the
        # blade. Opposite normals on the common edge cancel at a smooth join.
        self.face([q,q+2,q+1],col,True)
        span=self.r.uniform(.76,1.11)
        for j in range(n+1):
            s=2.*j/n-1.
            chord=1.-.071*s*s+.026*cos(s*11.)+.017*sin(21.*s)-.187*exp(-s*s*64.)
            loc=(forward*cos(span*s)+cross*sin(span*s))*chord
            bend=.249*s*s+.033*sin(s*9.8)-.125
            self.vertices.append(p+(forward*.28+loc*.72+face*bend)*length)
        for j in range(n):
            k=q+3+j
            u=1 if j>=n//2 else 2
            tex=[(.5,.04),(j/n,1.),((j+1)/n,1.)]
            self.uv_face([q+u,k,k+1],col,[(x*length,y*length) for x,y in tex],tex)
        self.face([q+1,q+2,q+3+n//2],col,True)

    def leaf(self,p,theta,length,width,rise,mat):
        # A sinusoidally arched blade with two halves and an asymmetric twist.
        d=Vector((cos(theta),sin(theta),0))
        cross=Vector((-sin(theta),cos(theta),0))
        p=Vector(p)
        seed=self.r.uniform(-1,1)
        curl=self.r.uniform(.352,.92) if rise>=0 else .38
        heart=mat in ("ivy","sage")
        sections=9 if length>.14 or heart else 5
        if getattr(self,"border",False) and width>.019:
            # Shaded understory. Curl the blade towards a raised, twisting
            # midrib, with the lobes behind the stalk on broader leaves.
            def surface(u,t):
                s=2.*u-1.
                f=sin(pi*t**(.63 if heart else .89))
                w=width*(.028+.97*f**(.61 if heart else .83))
                w*=1.+.06*sin(t*23.+1.92*seed+s)
                a=seed*t*.71+.26*sin(6.*t)
                side=cross*cos(a)+UP*sin(a)
                curl_up=UP*cos(a)-cross*sin(a)
                lobes=width*.53*sin(t*pi)**2*s*s if heart else 0.
                pos=p+d*(t*length-lobes)+cross*(width*seed*sin(pi*t))
                pos+=UP*(t*rise+length*curl*.75*sin(pi*t))
                return pos+side*(w*s)+curl_up*w*(.17*(1-abs(s))-.19*s*s+.06*sin(13.*t+s))
            q=len(self.vertices)
            for j in range(13):
                self.vertices.extend(surface(i/4,j/12) for i in range(5))
            for j in range(12):
                for i in range(4):
                    k=q+j*5+i
                    uv=[(u/4,v/12) for u,v in ((i,j),(i,j+1),(i+1,j+1),(i+1,j))]
                    self.uv_face([k,k+5,k+6,k+1],mat,[(u*width*2,v*length) for u,v in uv],uv)
            return
        rows=[]
        for j in range(sections+1):
            t=j/sections
            center=p+d*(length*t)+UP*(rise*t+curl*length*sin(t*pi))+cross*(seed*width*sin(t*pi))
            f=max(.017,sin(pi*t**(.56 if heart else .84)))**(.619 if heart else .836)
            w=width*f*(1.17 if heart else .93)
            lateral=cross*w+UP*(.57*seed*w*(t-.34))
            ridge=UP*(.153*w+.082*w*sin(t*8.))
            rows.append(len(self.vertices))
            self.vertices.extend((center-lateral,center+ridge,center+lateral))
        for j in range(sections):
            for side in (0,1):
                q=rows[j]+side
                uv=[(u*.5,v/sections) for u,v in [(side,j),(side,j+1),(side+1,j+1),(side+1,j)]]
                self.uv_face([q,q+3,q+4,q+1],mat,[(u*width*2.,v*length) for u,v in uv],uv)

    def fern(self,p,a,scale):
        d=Vector((cos(a),sin(a),0))
        q=Vector(p)
        for k in range(1,10):
            t=k/9
            u=p+d*(scale*t)+UP*(scale*(.47*t+.38*sin(pi*t)))
            self.rod(q,u,.0033,"kelp",4)
            for s in (-1,1):
                t2=(1.-.71*t)
                self.leaf(q,a+s*(1.21-.36*t),scale*.353*t2,scale*.079*t2,-scale*.10*t2,"sage" if k>4 else "leaf")
            q=u

    def blossom(self,p,scale,col):
        p=Vector(p)
        spin=self.r.uniform(0,tau)
        incline=self.r.uniform(.21,1.08)
        a=Vector((cos(spin),sin(spin),0))
        b=UP.cross(a)
        normal=UP*cos(incline)+a*sin(incline)
        plane=b.cross(normal)
        for k in range(9):
            t=k*tau/9
            d=(plane*cos(t)+b*sin(t))*self.r.uniform(.82,1.09)
            s=b*cos(t)-plane*sin(t)
            curl=self.r.uniform(.08,.37)
            q=len(self.vertices)
            for i in range(10):
                t=i*tau/10
                u=.60+.46*cos(t)
                w=(.21+.092*u)*sin(t)
                self.vertices.append(p+(u*d+w*s+normal*(.079+u*curl+.62*w*w))*scale)
            self.vertices.append(p+(.69*d+normal*(.69*curl+.035))*scale)
            for i in range(10):
                self.face([q+i,q+(i+1)%10,q+10],col,True)
        axis=normal.to_track_quat('Z','Y').to_matrix()
        self.rings([[p+axis@Vector((r*cos(tau*i/12),r*sin(tau*i/12),z))*scale
                     for i in range(12)] for z,r in ((-.09,.14),(.11,.285),(.23,.171),(.26,.051))],"saffron",True)


def grow_tree(m,seed,lean):
    m.r=Random(seed)
    m.vegetation=True
    rnd=m.r.uniform
    m.curved(0,0,.249,1.74,3.62,.507,.30,"chalkstone",True)
    m.curved(0,0,.509,1.58,3.45,.05,.26,"pebble")
    for s in (-1,1):
        for j in range(3):m.b(s*(.78-.099*j),0,.557,.093,2.98,.076,"oak",False,.015)
    m.hit(0,0,2.6,.51,.51,5.6)
    trunk=[Vector((x*lean,y,z)) for x,y,z in [(0,0,.441),(.04,-.034,1.18),(-.105,.018,2.26),
           (-.028,.131,3.39),(.216,.19,4.51),(.048,.101,5.93),(.18,.211,7.19),(-.13,.23,8.41)]]
    m.bark(trunk,[.324,.223,.198,.157,.121,.093,.052,.013],32,7)
    for i in range(8):
        a=i*2.4
        ray=Vector((.43*cos(a),.61*sin(a),0))
        m.bark([trunk[0]+ray*.96,trunk[0]+ray*.53+UP*.174,trunk[0]+ray*.38+UP*.291,
                trunk[0]+UP*rnd(.43,.88)],[.064,.088,.079,.048],10,3)
    # Layered, asymmetric broad sprays extend over the canal, leaving the doors clear.
    def train(p):
        # Guide the branch centreline clear of the balconies before generating
        # bark, twigs and leaves. Their cross sections retain their full size.
        x,y,z=p
        if x>.26:
            x=.26+(x-.26)/(1.+.94*(x-.26))
        return Vector((x*1.19 if x<0 else x,y,z))
    for i in range(19):
        a=i*2.399+lean
        j=2+i//4
        p=trunk[j].lerp(trunk[j+1],rnd(.05,.89))
        ray=Vector((cos(a)*.96,sin(a)*1.19,0))
        q=p+ray*rnd(.62,1.44)+UP*rnd(.61,1.49)
        mid=p.lerp(q,.49)+Vector((.15*sin(a),-.12*cos(a),-.149))
        w=.094-.0033*i
        m.bark([p,train(mid),train(q)],[w,w*.72,w*.36],11,4)
        for k in range(4):
            phase=a+rnd(-1.25,1.25)
            tip=q+Vector((.93*cos(phase),sin(phase)*1.21,rnd(.12,1.06)))*rnd(.54,1.4)
            limb=m.bark([train(q),train(q.lerp(tip,.46)+UP*rnd(-.21,.174)),train(tip)],
                        [w*.43,.018,.007],7,2)
            for l in range(7):
                t=phase+2.398*l
                u=.49+.51*l/6
                seg=min(3,int(4*u))
                anchor=limb[seg].lerp(limb[seg+1],4*u-seg)
                bud=train(q.lerp(tip,u)+Vector((.91*cos(t),1.24*sin(t),rnd(-.72,1.32)))*rnd(.3,.78))
                m.rod(anchor,bud,.012,"bark",5,.0035)
                col=m.r.choice(("ginkgo","goldleaf","honey","shadowleaf","ginkgo","bronzeleaf"))
                for leaf in range(15):
                    s=(leaf+.5)/15
                    a0=2.4*leaf+phase
                    root=anchor.lerp(bud,.11+.89*s**.61)
                    m.fan(root,a0,rnd(.097,.173),rnd(-1.19,.78),rnd(-.86,.92),col if leaf%5 else "goldleaf",12)
    for j in range(147):
        a=rnd(0.,tau)
        x,y=rnd(.72,2.63)*cos(a),rnd(1.41,3.45)*sin(a)
        if abs(x)>.91 or abs(y)>1.86:
            m.fan(Vector((x,y,.015)),a,rnd(.049,.094),.034,0.,m.r.choice(("honey","goldleaf")),10)
    for j in range(12):
        x,y=rnd(-.31,.31),rnd(-1.48,1.48)
        m.leafy(x,y,.534,.412,.46,n=11)
        m.fern(Vector((x,y,.557)),j*2.399,.467)
    for k in range(9):
        m.fern(Vector((rnd(-.32,.1),rnd(-1.48,1.47),.628)),2.97+.95*sin(k*2.4),rnd(.416,.73))
    return m


def plant_border(m):
    m.border=True
    m.curved(0,0,.22,1.14,3.58,.462,.24,"fog",True)
    m.curved(0,0,.444,1.19,3.62,.101,.263,"chalkstone")
    m.curved(0,0,.492,1.04,3.46,.064,.26,"pebble")
    rnd=m.r.uniform
    for j in range(17):
        x,y=rnd(-.19,.38),rnd(-1.52,1.52)
        m.leafy(x,y,.53,rnd(.21,.455),rnd(.28,.665),n=13)
        m.fern(Vector((x,y,.628)),j*2.4,rnd(.389,.577))
        for k in range(7):
            dx,dy=rnd(-.216,.19),rnd(-.245,.245)
            z=rnd(.804,1.18)
            tip=Vector((x+dx,y+dy,z))
            stem=Vector((x,y,.53))
            bend=Vector((rnd(-.064,.064),rnd(-.064,.064),0))
            for h in range(1,5):
                node=Vector((x,y,.53)).lerp(tip,h*.25)+bend*sin(h*pi*.25)
                m.rod(stem,node,.0028,"kelp",5,.0026)
                stem=node
            m.blossom(tip,rnd(.024,.046),"paper" if j%6 else "blush")
    for i in range(38):
        a=rnd(0.,tau)
        p=Vector((rnd(-.39,.31),rnd(-1.52,1.52),.523))
        for k in range(6):
            m.leaf(p,a+k*2.4,rnd(.094,.205),rnd(.012,.018),rnd(.041,.121),
                   m.r.choice(("ivy","kelp","evergreen","leaf")))
    for i in range(12):
        y=-1.48+i*.266
        m.fern(Vector((-.385,y,.558)),pi+.633*sin(i*2.3),rnd(.336,.516))
        for k in (-1,1):
            origin=Vector((-.379,y,.563))
            for t in range(5):
                a=pi+k*.62+.28*cos(t*6.61+i)
                m.leaf(origin,a,rnd(.112,.206),rnd(.046,.089),rnd(-.126,.18),"ivy" if t%2 else "sage")
                origin+=Vector((-.049,k*.022,-.028))
    return m

def pillow(m,base,span,thickness,col,upright=False,angle=0.):
    # Two convex panels share a puckered sewn perimeter, with a raised welt.
    def skin(u,v,face=1):
        x,y=2*u-1,2*v-1
        weight=(max(0,1-x*x)*max(0,1-y*y))**.393
        crease=.026*cos(y*34+x*7)*abs(x)**6+.019*cos(x*46-y*3)*abs(y)**5
        h=face*thickness*(weight*(.93+.041*cos(14*y+3*x))+crease+.04)
        xx=span[0]*(.53*x-.031*x*y*y+.009*cos(12*y)*x)
        yy=span[1]*(.51*y-.026*y*x*x+.007*cos(14*x)*y)
        if upright:
            q=Vector((h-yy*.24+.015*cos(4*y),xx,yy))
        else:
            q=Vector((xx,yy,h+.021*sin(y*2+x*1.2)))
        return (base[0]+q.x*cos(angle)-q.y*sin(angle),base[1]+q.y*cos(angle)+q.x*sin(angle),base[2]+q.z)
    for face in (-1,1):
        m.patch(20,16,lambda u,v:skin(u if face==1 else 1.-u,v,face),col,*span)
    for j in range(4):
        for k in range(12):
            def edge(t):
                return skin(*[(t,0),(1,t),(1-t,1),(0,1-t)][j],0)
            m.rod(edge(k/12),edge((k+1)/12),.0065,"flax" if col=="cotton" else col,5)


def bedding(m):
    pillow(m,(.947,2.606,.798),(.604,.738),.136,"cotton",False,.122)
    pillow(m,(.958,3.407,.81),(.66,.753),.154,"linen",False,-.094)
    # Several gathered folds wrap the forward edge instead of stopping at the mattress.
    def duvet(u,v):
        a=u*tau
        wave=.016*cos(4*a+6*v)+.009*sin(8*a-12*v)+.008*cos(14*v+4*a)+.012*sin(11*u+4*v)
        seam=abs(sin(4*pi*u))*abs(sin(5*pi*v))
        drop=max(0.,.11-v)/.11
        y=2.138+1.795*max(.0,v-.066)-.044*drop+.012*cos(a*3+v*12)
        z=.765+.019*seam**.49+wave+.049*sin(u*pi)*sin(pi*v)-.251*drop**1.39
        return (1.293+u*2.053+.042*sin(3*v*pi+1.91)*((1-u)**6+u**6),y,z)
    m.patch(60,52,duvet,"quilt",2.05,1.86)
    m.patch(52,6,lambda u,v:(duvet(u,0)[0],duvet(u,0)[1]-.001,duvet(u,0)[2]+v*.024),"flax",2.05,.024)
    def throw(u,v):
        p=duvet(.756+u*.201,v)
        return (p[0]+.017*sin(8*v),p[1]-.017*(1.-v)**15,p[2]+.024+.013*cos(4*tau*u+3*v))
    m.patch(26,40,throw,"flax",.411,1.847)
    for j in range(30):
        x,y,z=throw(j/30,0)
        m.rod((x,y,z+.004),(x+.011*cos(j),y,z-.049-.014*sin(j*6.83)),.003,"cotton",5)
    # The drape is continuous, pinched under the top track and looser at the hem.
    def fabric(u,v):
        t=8.5*u*tau+.276*sin(5*v+u*11)+.149*sin(2*v+u*7)
        return (.331+u*(.876-.176*v)+.022*sin(4*v+u*15),
                2.001+(.061-.016*v)*sin(t)+.015*cos(t*2.04),
                .322+1.921*v+(.021*cos(t)+.027*sin(u*9.1))*(1-v))
    m.patch(106,18,fabric,"curtain",1.75,1.92)
    for f in (.018,.96):
        m.patch(106,1,lambda u,v:(fabric(u,f+.009*v)[0],fabric(u,f+.009*v)[1]-.004,fabric(u,f+.009*v)[2]),"flax",1.75,.012)
    for i in range(9):
        m.hoop(.366+i*.08,2.04,2.264,.05,.007,"bronze",pi/2,16)


def shawl(m):
    # Loose cloth laid over one chair with tasseled ends.
    def fall(u,v):
        phase=4*u*tau+.558*cos(3.82*v+u*9.)
        x=2.319+.021*sin(phase)+.085*sin((v-.43)*pi*1.54)
        y=.021+u*.33+.037*cos(v*2+u*4)-v*.042
        z=.91-.57*abs((v-.45)*2.)**1.28+.012*sin(phase)+.08*u
        return (x,y,z)
    m.patch(48,26,fall,"flax",.516,1.01)
    for i in range(22):
        x,y,z=fall(i/22,1)
        m.rod((x,y,z+.005),(x+.022*sin(6.*i),y+.008,z-.061-.012*sin(71.*i)),.004,"piping",5)


def towel(m,x,y,z,width,height,kind):
    def cloth(u,v):
        f=(v-.5)*2.
        t=3.4*tau*u+.88*sin(f+u*5.)+.83*cos(u*8.-v)
        return (x+(u-.5)*width+.018*sin(v*3.49+u*5.)*f,
                y+tanh(f*16.)*(.029+.017*sin(t))+.024*f*sin(t+.21),
                z+.044+.01*cos(t*.9)-height*(abs(f)**1.11)+.013*sin(5*u)-.011*f)
    m.patch(44,28,cloth,kind,.46,height*2)
    for a in (.052,.088,.912,.948):
        def binding(u,v):
            q=cloth(a+u*.017,v)
            return (q[0],q[1]+(.003 if v>.5 else -.003),q[2]+.001)
        m.patch(2,28,binding,"piping",.01,height*2)


def utensils(m,x,y,z):
    # The hook bends over the rail. Shallow bowls are concave at the front.
    for j in range(5):
        X=x+j*.206
        steel=j in (0,1,4)
        length=(.284,.217,.263,.199,.252)[j]
        mat="fog" if steel else "oak"
        m.hoop(X,y,z-.017,.041,.006,"brass",pi/2,20)
        m.rod((X,y,z-.049),(X,y+.016,z-length),.014,mat,12,.008)
        h=z-length-.042
        if j in (1,3):
            m.b(X,y+.017,h,.086,.019,.103,mat,False,.008)
            for k in (-1,0,1):
                m.b(X+k*.02,y+.027,h,.009,.004,.064,"kelp",False,.003)
        else:
            m.rings([[(X+.052*r*cos(tau*i/28),y+off,h+.071*r*sin(tau*i/28))
                      for i in range(28)] for r,off in ((.15,-.017),(.48,-.012),(.83,-.001),
                      (1.,.017),(.95,.021),(.791,.006),(.472,-.006),(.121,-.011))],mat,True)

