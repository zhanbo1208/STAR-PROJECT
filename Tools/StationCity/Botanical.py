"""Layered planting for the social decks. All sizes in metres.
A single mesh per botanical species / planting module, repeated in local space.
"""
from math import sin, cos, pi, tau, sqrt
from mathutils import Vector as V
from Ginkgo import Model
from GinkgoCraft import UP
from Blocks import finishes

GREEN=("evergreen","leaf","ivy","fern","sage")
LIGHT=("ivy","leaf","sage","sage","moss")


def axis(a):
    return V((cos(a),sin(a),0))


class Plant(Model):
    def __init__(self,seed):
        super().__init__(seed)
        self.vegetation=True

    def blade(self,p,a,length,width,lift,kind,petal=False,n=5):
        # Curved compound surface with a central fold, a rolling edge
        # and a continuous UV from stem to tip. The FBX is two-sided.
        u=axis(a)
        v=axis(a+pi*.5)
        p=V(p)
        turn=self.r.uniform(-.74,.74)
        curl=self.r.uniform(.11,.33)*length
        tip=.27 if petal else .01
        cols=4 if petal or width>.095 else 2
        uv=finishes.index(kind)
        pos=len(self.vertices)
        for j in range(n+1):
            f=j/n
            bell=sin(pi*f)
            t=f*(1.19-.19*f)
            center=p+u*(length*(f-.23*bell if petal else t))+v*(width*turn*.46*bell)
            center+=UP*(lift*f+(-.19*lift*bell if petal else curl*bell))
            r=width*(.024+.976*max(0.,sin(pi*(f**(1.43 if petal else .88))))**(.55 if petal else .8)+tip*f**6)
            angle=turn*(.24+.9*f)
            side=v*cos(angle)+UP*sin(angle)
            normal=(UP*length-u*lift).normalized()
            for i in range(cols+1):
                s=i*2/cols-1.
                ridge=.38*s*s if petal else .13-.316*abs(s)+.064*sin(11*f+s)
                self.vertices.append(center+side*(s*r)+normal*(ridge*r))
        for j in range(n):
            for i in range(cols):
                k=pos+j*(cols+1)+i
                self.faces.append(([k,k+cols+1,k+cols+2,k+1],True))
                st=((i/cols,j/n),(i/cols,(j+1)/n),((i+1)/cols,(j+1)/n),((i+1)/cols,j/n))
                self.uvs.append([((uv%8+.08+.84*x)/8,1-(uv//8+.08+.84*y)/4) for x,y in st])
                self.metric.append([(x*width*2,y*length) for x,y in st])

    def flower(self,p,a,r,kind="paper",large=False):
        p=V(p)
        if large:
            for i in range(9):
                h=r*(.36+.18*(i%3)+.061*i)
                self.blade(p,a+2.4*i,r*(1.2-.083*i),r*.395,h,
                           "porcelain" if i<5 else "paper",True,7)
            self.cylinder(p.x,p.y,[(p.z,.019),(p.z+.039,.03),(p.z+.079,.012)],"lemon",10)
        else:
            # Simpler corollas are only 5–9 cm across.
            for i in range(5):
                b=a+1.257*i
                u,v=axis(b),axis(b+1.571)
                k=len(self.vertices)
                self.vertices.extend([p,p+r*(.61*u-.356*v+.26*UP),p+r*(u+.431*UP),
                                      p+r*(.62*u+.364*v+.25*UP),p+r*(.59*u+.13*UP)])
                for f in range(4):
                    self.face([k+f,k+(f+1)%4,k+4],kind,True)
            k=len(self.vertices)
            self.vertices.extend([p+UP*.32*r]+[p+r*(axis(i*tau/5)*.32+UP*.15) for i in range(5)])
            for i in range(5):self.face([k,k+1+i,k+1+(i+1)%5],"lemon",True)

    def frond(self,p,a,L,H):
        q=p
        for j in range(1,13):
            f=j/12
            u=a+.23*sin(f*3.4)
            point=p+axis(u)*L*f+UP*H*(1.74*f-1.19*f*f)
            self.rod(q,point,.008*(1-.73*f),"sage",5)
            for s in (-1,1):
                r=L*(.19-.13*f)*self.r.uniform(.91,1.28)
                self.blade(point,u+s*(1.32-.65*f),r,r*.163,-.32*r,self.r.choice(LIGHT),n=3)
            q=point

    def trailing(self,p,a,h):
        last=p
        steps=round(12*h)
        for k in range(1,steps+1):
            f=k/steps
            pt=p+axis(a)*(.085+.093*sin(pi*f))+axis(a+1.571)*.066*sin(8*f)+UP*(.044-h*f)
            self.rod(last,pt,.004,"kelp",4)
            for s in (-1,1):
                l=self.r.uniform(.078,.142)*(1.-.31*f)
                self.blade(pt,a+s*(1.19+.48*sin(k*5.3)),l,.427*l,-.74*l,self.r.choice(GREEN),n=4)
            last=pt

    def bouquet(self,p,h,kind):
        q=p+UP*h
        self.rod(p,q,.006,"fern",5)
        for j in range(7):
            a=j*2.4
            self.blade(p+UP*h*.076*j,a,.143,.059,.111,self.r.choice(GREEN))
        for i in range(23):
            a=i*2.4
            t=sqrt(i/23)
            loc=q+axis(a)*.143*t+UP*(.113*sqrt(1.-t*t))
            if i%3==0:self.rod(q-UP*.075,loc,.004,"leaf",4)
            self.flower(loc,a,.034+.015*self.r.random(),kind)


def crown(bloom=False):
    m=Plant(8221 if bloom else 1761)
    r=m.r
    spine=[(0,0,-.06),(.083,.03,.326),(-.065,.051,.686),(.019,-.071,1.03),
           (.156,-.019,1.44),(.083,.126,1.847),(-.04,-.044,2.23),(.127,.013,2.66)]
    m.bark(spine,[.196,.139,.123,.099,.073,.056,.034,.009],24,5)
    for j in range(6):
        d=axis(j*2.399)
        m.bark([(0,0,.29),d*.182+UP*.056,d*.409-UP*.02],[.063,.061,.005],9,3)
    for i in range(15):
        a=2.399*i+.5+r.uniform(-.24,.24)
        f=i/15
        u,v=axis(a),axis(a+pi*.5)
        t=2.84+f*3.78
        start=V(spine[int(t)]).lerp(V(spine[int(t)+1]),t-int(t))
        end=start+u*(1.182-.649*f+r.uniform(-.13,.17))+UP*r.uniform(.34,.62)
        elbow=start.lerp(end,.55)+v*r.uniform(-.241,.24)+UP*r.uniform(-.13,.07)
        m.bark([start,start.lerp(elbow,.48)+UP*.093,elbow,end-u*.13-UP*.102,end],
               [.056*(1-f*.51),.038,.026,.015,.007],11,3)
        for j in range(6):
            b=a+(1 if j%2 else -1)*r.uniform(.23,1.56)
            q=elbow.lerp(end,(j//2)/2)
            if j in (2,3):q=end-u*.13-UP*.102
            tip=q+axis(b)*r.uniform(.22,.552)+UP*r.uniform(.15,.571)
            bend=q.lerp(tip,.49)+axis(b-.89)*.107
            m.bark([q,bend,tip],[.013,.009,.003],6,2)
            for k in range(3):
                stem=q if k==0 else bend if k==1 else tip
                heading=b+r.uniform(-1.86,1.86)
                bud=stem+axis(heading)*r.uniform(.16,.343)+UP*r.uniform(-.11,.28)
                m.rod(stem,bud,.0048,"bark",5,.002)
                for l in range(6 if bloom else 10):
                    rot=heading+(-1 if l%2 else 1)*r.uniform(.38,1.98)
                    base=stem.lerp(bud,(l+1)/(6 if bloom else 10))
                    size=r.uniform(.113,.224)
                    color=r.choice(LIGHT if l>6 else GREEN)
                    m.blade(base,rot,size,size*r.uniform(.218,.352),r.uniform(-.147,.158),color,n=6)
                if bloom and (k==2 or (k==1 and j%2)):
                    m.flower(bud,heading,r.uniform(.103,.169),large=True)
                if not bloom and r.random()<.21:
                    m.flower(bud,heading,.043)
            if not bloom:
                for k in range(1+(i+j)%3//2):
                    pos=tip if k==0 else bend
                    size=r.uniform(.062,.091)
                    base=pos-UP*(size+r.uniform(.048,.157))
                    m.rod(pos,base,.0038,"fern",5)
                    m.cylinder(base.x,base.y,[(base.z+size*.92*sin(j*.215-1.505),size*cos(j*.215-1.505))
                                      for j in range(15)],"saffron" if r.random()>.14 else "lemon",20)
                    for s in range(3):
                        m.blade(base+UP*size*.91,b+2.094*s,.041,.014,-.009,"fern",n=3)
    m.hit(0,0,.57,.21,.21,1.16)
    return m


def border(warm):
    """An understorey clump centred at the planting datum. Diameter 1.35m."""
    m=Plant(618 if warm else 464)
    r=m.r
    for j in range(6):
        a=j*2.4
        p=axis(a)*(.3+.135*r.random())
        for k in range(13):
            L=r.uniform(.157,.384)
            m.blade(p,a+k*2.4,L,L*r.uniform(.131,.329),r.uniform(.102,.467),r.choice(GREEN),n=7)
        if j%2:
            m.bouquet(p,r.uniform(.292,.479),("paper" if j==3 else ("lemon" if warm else "blush")))
        for i in range(4):
            q=p+axis(i*1.57)*.146
            b=q+axis(a)*.058+UP*r.uniform(.256,.438)
            m.rod(q,b,.004,"fern",5)
            m.flower(b,a,.054,"porcelain" if i else "saffron")
    for j in range(7):
        m.frond(UP*.052,j*2.4,r.uniform(.427,.759),r.uniform(.641,1.11))
    for i in range(38):
        a=r.uniform(0,tau)
        m.blade(axis(a)*.233,a,r.uniform(.213,.578),.031,r.uniform(.248,.707),r.choice(LIGHT))
    return m


def fern():
    m=Plant(934)
    m.bark([(0,0,-.03),(-.072,.026,.493),(.047,.057,1.041),(0,0,1.61)],
           [.117,.088,.081,.14],16,5)
    for j in range(19):
        a=j*2.4
        m.frond(UP*(1.475+j*.011),a,m.r.uniform(1.121,1.594)-.023*j,.384+.095*j)
    for j in range(13):
        m.blade(UP*1.58,j*2.4,.421,.044,.829,m.r.choice(LIGHT))
    return m


def curtain():
    """Front faces +X, hangs from a 1.60m rail."""
    m=Plant(275)
    for j in range(10):
        y=(j-4.5)*.152
        p=V((0,y,0))
        m.trailing(p,m.r.uniform(-.32,.32),m.r.uniform(.373,1.36))
        for i in range(9):
            m.blade(p,2.4*i,m.r.uniform(.141,.296),m.r.uniform(.041,.079),m.r.uniform(.054,.278),m.r.choice(GREEN))
        if j%3==1:m.bouquet(p,.227,"blush" if j==1 else "paper")
    return m


def water_flowers():
    m=Plant(740)
    for j in range(38):
        a=j*2.4
        p=axis(a)*m.r.uniform(.083,.386)
        m.blade(p,a,.347,.038,m.r.uniform(.48,1.06),m.r.choice(LIGHT))
        if j%3==2:
            q=p+axis(a)*.126+UP*m.r.uniform(.759,1.36)
            m.rod(p,q,.008,"fern",5)
            for i in range(3):
                m.blade(q,a+i*tau/3,.098,.046,.115,"lemon",True,5)
                m.blade(q,a+1+i*tau/3,.121,.052,-.056,"paper",True,5)
        elif j%3==1:
            q=p+axis(a)*.056+UP*m.r.uniform(.624,1.156)
            m.rod(p,q,.006,"sage",5)
            for i in range(13):
                u=axis(i*2.4)
                m.flower(q+u*(.039-.002*i)+UP*i*.016,a,.027-i*.001,"blush")
    return m


def planting():
    return dict(Citrus=crown,Magnolia=lambda:crown(True),Marigolds=lambda:border(True),
                Hydrangeas=lambda:border(False),TreeFern=fern,Garland=curtain,WaterIris=water_flowers)
