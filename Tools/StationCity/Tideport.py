"""Tideport passenger landmarks. Run in Blender 5.3 with optional -- model names.
West sites use GinkgoStreet::Frame(stop), in deck metres. See Stations/Prompts.md.
"""
import os
import sys
from math import pi, tau, sin, cos, sqrt
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from Ginkgo import Model, publish
import Botanical
import Berth
import Promenades
import UpperGardens


def arc(m, x, y, r0, r1, z, h, a0, span, mat, steps=64):
    # Swept joinery and pressure flashings. Independent faces keep trim edges sharp.
    def ring(a):
        return [(x+r*cos(a), y+r*sin(a), t)
                for r,t in ((r0,z),(r1,z),(r1,z+h),(r0,z+h))]
    m.rings([ring(a0+span*i/steps) for i in range(steps+1)],mat,False,abs(span)<tau)


def plinth(m,x,y,r,z,h,mat,solid=True):
    m.cylinder(x,y,[(z,r*.956),(z+.04,r),(z+h-.056,r),(z+h,r*.97)],mat,64)
    if solid:
        # Narrow stepped boxes follow the rim and don't claim the corners.
        for j in range(-5,6):
            m.hit(x,y+j*r*2/11,z+h/2,2*r*sqrt(1-(j/5.5)**2),r*2/11,h)


def pendant(m,x,y,z,top,r=.36):
    m.strip((x,y,z),(x,y,top),.019,"bronze")
    m.cylinder(x,y,[(z-.032,r*.89),(z+.05,r),(z+.249,r*.87),(z+.385,r*.51)],"lamp",32)
    m.cylinder(x,y,[(z+.31,r*.70),(z+.42,r*.45),(z+.45,r*.15)],"brass",32)
    m.hoop(x,y,z,r*.96,.016,"bronze")


def shade(m,x,y,z):
    m.cylinder(x,y,[(z,.146),(z+.029,.148),(z+.08,.043),(z+.34,.023)],"brass",24)
    m.cylinder(x,y,[(z+.278,.222),(z+.31,.223),(z+.519,.137)],"lamp",32)
    for h,r in ((.278,.22),(.513,.138)):
        m.hoop(x,y,z+h,r,.009,"bronze",segments=32)


def plaque(m,x,y,z,caption,width,finish="glint",forward=-1,axis="y",height=.80):
    # Convert the physical sign's glyphs to outlines once, independent of game UI fonts.
    font=Path(os.getenv("TIDEPORT_FONT",r"C:/Windows/Fonts/simhei.ttf"))
    curve=bpy.data.curves.new("Lettering","FONT")
    curve.font=bpy.data.fonts.load(str(font),check_existing=True)
    curve.body=caption
    curve.resolution_u=4
    letters=bpy.data.objects.new("Casting",curve)
    bpy.context.collection.objects.link(letters)
    bpy.context.view_layer.update()
    geo=letters.to_mesh()
    assert len(geo.polygons)>0,caption
    coords=[v.co for v in geo.vertices]
    low,high=[Vector([f(v[j] for v in coords) for j in range(2)]) for f in (min,max)]
    scale=min((width-.39)/(high.x-low.x),height*.58/(high.y-low.y))
    def local(u,t,h):
        a,b=(forward*t,-forward*u) if axis=="x" else (forward*u,forward*t)
        return x+a,y+b,z+h
    def plate(w,d,h,t,level,mat):
        m.b(*local(0,t,level),*( (d,w) if axis=="x" else (w,d) ),h,mat,False,.032)
    plate(width+.06,.139,height+.06,-.02,0,"brass")
    plate(width,.125,height,0,0,"sea")
    plate(width-.19,.012,.04,.063,-height*.392,finish)
    base=len(m.vertices)
    for v in coords:
        u,h=(Vector(v[:2])-(low+high)*.5)*scale
        m.vertices.append(local(u,.074,h+.027))
    for p in geo.polygons:
        m.face([base+j for j in p.vertices],"milk")
    letters.to_mesh_clear()
    bpy.data.objects.remove(letters,do_unlink=True)
    bpy.data.curves.remove(curve)


def vault():
    m=Model(808)
    # A three-bay barrel following the glazed facade. Retain clear routes
    # x=3.22 (stair), y=-21.25 (crossing), x=21.45 (inner street).
    for y in (-19.04,-10.63,-2.22):
        for lo,hi,t,finish in [(0,1.06,.86,"hull"),(.055,.964,.91,"chalk"),
                               (.21,.74,.94,"plaster"),(.782,.845,.953,"bronze")]:
            def arch(w):
                p=[(.37+w,-.18),(.37+w,9.63)]
                for i in range(1,19):
                    a=i*pi/36
                    p.append((4.29-(3.92-w)*cos(a),9.63+(3.92-w)*sin(a)))
                p.append((17.96,13.55-w))
                for i in range(1,19):
                    a=i*pi/36
                    p.append((17.96+(3.92-w)*sin(a),9.63+(3.92-w)*cos(a)))
                return p+[(21.88-w,-.18)]
            m.rings([[(x,y-t/2,z),(x,y+t/2,z),(u,y+t/2,v),(u,y-t/2,v)]
                     for (x,z),(u,v) in zip(arch(lo),arch(hi))],finish,True)
        for x,s in ((1.42,1),(20.83,-1)):
            m.hit(x-s*.52,y,5,1.05,.93,10.4)
            for h in (1.16,3.3,8.29,8.65,9.42):
                m.b(x-s*.51,y,h,1.12,.99,.116 if h>8 else .23,"sea" if h<2 else "brass" if h==3.3 else "saffron",False,.024)
            for h,length in ((5.57,3.39),(8.96,.4)):
                for dx,d,ink in ((0,.62,"bronze"),(.021,.52,"ink")):
                    m.arch(x+s*dx,y,h,.124,d,length-dx*5,min(.25,length*.36),ink)
            m.sconce(x+s*.075,y,2.34,s)
            for dy in (-.31,.31):
                for h in (.92,2.95,3.69,7.64):
                    m.strip((x,y+dy,h),(x+s*.08,y+dy,h),.038,"bronze")
    for y in (-14.835,-6.425):
        m.b(.44,y,.312,.66,7.51,.68,"sea",True,.05)
        for h in (.8,1.12,5.29,10.34):
            m.strip((.8,y-3.98,h),(.8,y+3.98,h),.05 if h<2 else .105,"brass" if h!=1.12 else "walnut")
        for j in (-1,0,1):
            m.b(.8,y+3.05*j,.569,.052,.06,1.1,"bronze")
        for x in (2.44,19.81):
            for side in (-1,1):
                m.strip((x+side*.145,y-4.2,11.82),(x+side*.145,y+4.2,11.82),.116,"sea")
    # Entry / exit beyond the stair stays open under both sides of the canopy.
    for x in (4.8,17.45):
        m.b(x,-10.64,12.19,.44,24.2,.32,"hull")
        m.b(x,-10.64,11.998,.233,23.76,.064,"milk")
    return m


def deck(m,finish,accent,base_only=False):
    # Thin landings stepping onto the existing pressure deck. Never bridge the stair cut.
    m.b(11.41,-10.035,-.074,22.32,17.922,.148,finish,True)
    m.b(17.60,-23.98,-.074,9.20,9.966,.147,finish,True)
    m.b(.838,-23.98,-.074,1.20,9.966,.147,finish,True)
    for i in range(3):
        m.b(11.41,-.901+i*.34,-.073*(i+1)-.048,22.32,.34,.096,finish,True)
        m.b(11.41,-1.023+i*.34,-.073*(i+1),22.32,.036,.006,"brass")
    for i in range(2):
        m.b(22.749+.358*i,-14.983,-.09*(i+1)-.054,.358,27.85,.108,finish,True)
    for x in (2.09,20.17):
        for dx in (0,.089):
            m.b(x+dx,-10.026,.004,.04,17.856,.006,"brass" if dx else accent)
    if base_only:return m
    return walls(m)


def walls(m):
    # Slatted service wall and deep arch to the following street.
    for y in (-18.4,-15.73,-13.06,-10.39,-7.72,-5.05,-2.38):
        m.b(22.28,y,6.81,.312,2.66,13.9,"sea",True)
        m.arch(22.08,y,6.33,.142,2.56,11.91,.47,"walnut")
        for j in range(-4,5):
            m.b(21.971,y+j*.251,6.39,.103,.077,11.19,"cedar")
    for x in (6.86,15.38):
        m.b(x,-1.46,7.68,8.51,.32,8.97,"sea",False,.058)
        m.b(x,-1.71,3.22,8.46,.152,.17,"brass")
        m.b(x,-1.72,3.10,8.46,.11,.056,"lamp")
        for k in range(5):
            m.b(x+(k-2)*1.68,-1.705,7.83,1.61,.18,8.61,"indigo",False,.052)
            m.b(x+(k-2)*1.68,-1.821,7.83,.049,.04,8.21,"brass")
    m.b(11.14,-1.45,13.82,20.75,.37,3.6,"hull")
    # Recessed map cases flank the open centre aisle. Short returns leave
    # two alternate routes past the bookcases and window-side landing.
    for x in (6.331,15.92):
        m.b(x,-1.55,1.467,6.979,.349,3.243,"hull",True,.047)
        m.b(x,-1.761,.462,6.98,.174,1.056,"sea")
        m.b(x,-1.898,1.039,7.137,.551,.12,"oak",False,.044)
        for k in range(12):
            u=x-3.22+.584*k
            m.b(u,-1.749,2.026,.572,.119,1.971,"cedar")
            for dx in (-.2,-.09,.02,.13,.24):
                m.b(u+dx,-1.833,2.084,.039,.068,1.91,"walnut")
            if k in (0,1,2,9,10,11):
                m.leafy(u,-1.968,1.129,.325,.634,n=9)
            m.b(u,-1.864,.603,.076,.07,.531,"bronze")
        # A small backlit brass schematic of the wheel and the five calls.
        m.b(x,-1.893,2.068,3.28,.139,1.649,"brass",False,.055)
        m.b(x,-1.949,2.068,3.197,.098,1.566,"sea",False,.051)
        for q in (.37,.51,.55):
            m.tube([(x-.869+q*cos(i*pi/28),-2.013,2.066+q*sin(i*pi/28)) for i in range(57)],.014,"glint")
        for i in range(5):
            u=x-.075+.321*i
            m.b(u,-2.016,2.422,.222,.023,.05,"brass")
            globe(m,u,-2.018,2.206,.046,"milk" if i else "saffron",12)
            m.b(u,-2.022,1.907,.209,.03,.024,"piping")
        m.b(x+.574,-2.016,2.203,1.29,.02,.023,"glint")
        m.b(x+.574,-2.016,1.724,1.479,.02,.057,"brass")
    for u in (9.85,12.401):
        m.b(u,-1.645,1.495,.173,.512,3.219,"bronze",True,.052)
        m.b(u,-1.933,2.15,.068,.052,.82,"lamp")
    m.b(11.13,-1.52,2.961,2.58,.418,.301,"sea")
    m.b(11.13,-1.741,2.961,1.787,.024,.05,"milk")
    # An illuminated cornice and narrow glazed lights break up the upper infill.
    for h in (9.92,11.88):
        m.b(11.13,-1.929,h,18.11,.393,.144,"bronze")
    for j in range(18):
        u=2.601+1.004*j
        m.b(u,-1.881,10.9,.941,.104,1.74,"navy",False,.033)
        m.b(u,-1.952,10.866,.785,.036,1.564,"window",False,.012)
        m.b(u,-1.996,10.107,.786,.02,.03,"glint")
    for x in (2.86,19.40):
        m.b(x,-1.512,1.603,.396,.47,3.21,"sea",True,.041)
    for x in (3.34,18.91):
        m.b(x,-1.43,1.81,.291,.306,3.58,"bronze",True)
    return m


def globe(m,x,y,z,r,mat,n=32):
    m.cylinder(x,y,[(z+r*sin(a),r*cos(a)) for a in
                    [-1.552+3.104*i/(n//2) for i in range(n//2+1)]],mat,n)


def observatory():
    m=deck(Model(227),"indigo","aqua")
    m.b(11.14,-10.76,13.75,17.26,22.39,.22,"indigo")
    for i in range(680):
        x,y=m.r.uniform(2.64,19.6),m.r.uniform(-21.8,-.31)
        r=m.r.uniform(.014,.061)
        m.b(x,y,13.606,r,r,.045,"milk" if i%3 else "lamp")
    x,y,z=7.86,-9.87,6.71
    # Engraved transit circle with a canted ecliptic, counterweights and telescope.
    for r,w,mat in [(4.47,.163,"bronze"),(4.35,.068,"brass"),(4.76,.042,"brass"),(3.65,.052,"brass")]:
        # Vertical in XZ. The other rings rotate around this axis.
        m.rings([[(x+(r+w*cos(j*pi/6))*cos(a),y+w*sin(j*pi/6),z+(r+w*cos(j*pi/6))*sin(a))
                  for j in range(12)] for a in (i*tau/160 for i in range(161))],mat,True,False)
    for i in range(180):
        a=i*pi/90
        m.strip((x+4.43*cos(a),y-.151,z+4.43*sin(a)),(x+(4.73 if i%5==0 else 4.59)*cos(a),y-.154,z+(4.73 if i%5==0 else 4.59)*sin(a)),.024 if i%5==0 else .011,"glint",6)
    for r,tilt in [(3.88,.39),(3.29,1.32),(2.18,-.87),(1.74,.06)]:
        m.hoop(x,y,z,r,.058,"brass",tilt,128)
    for s in (-1,1):
        m.strip((x+s*3.57,y,z+2.59),(x+s*3.57,y,13.69),.054,"bronze")
        m.strip((x,y,z),(x+s*4.43,y,z),.049,"brass")
        globe(m,x+s*2.35,y,z,.219,"brass")
    m.strip((x,y,1.91),(x,y,12.04),.074,"brass")
    globe(m,x,y,z,.756,"navy",56)
    for lat in range(-3,4):
        m.hoop(x,y,z+.758*sin(.3*lat),.758*cos(.3*lat),.014,"brass",segments=64)
    for i in range(5):
        m.hoop(x,y,z,.76,.013,"brass",i*pi/5,64)
    plinth(m,x,y,1.31,0,.34,"sea")
    m.cylinder(x,y,[(.34,.74),(.56,.41),(1.96,.112),(2.17,.273)],"bronze",48)
    for r in (1.42,1.53,2.86,3.01):
        m.hoop(x,y,.007,r,.013,"brass",segments=128)
    for i in range(37):
        m.b(x,-18.81+i*.481,.008,.462 if i%5==0 else .18,.027,.009,"glint")
    m.b(x,-10.064,.006,.064,17.864,.007,"brass")
    def scope(p,size):
        vect=Vector((-.782,-.441,.44)).normalized()
        for a,b,r,mat in [(-1.1,1.2,.143,"bronze"),(-1.27,-.99,.067,"ink"),(.71,1.3,.201,"brass"),(1.29,1.318,.17,"navy"),(-.22,.22,.19,"sea")]:
            m.strip(p+vect*(size*a),p+vect*(size*b),size*r,mat,32)
    scope(Vector((x+1.78,y-1.37,z-2.33)),1.42)
    m.strip((x,y,z),(x+1.78,y-1.37,z-2.33),.05,"bronze")
    for py in (-14.2,-5.9):
        scope(Vector((2.81,py,1.44)),.81)
        for a in range(3):
            m.strip((2.81+.55*cos(a*tau/3),py+.55*sin(a*tau/3),.024),(2.81,py,1.46),.032,"walnut")
        m.hit(2.81,py,.86,.74,.74,1.73)
    # Split-level reading gallery, individual books, accessible stair at the south end.
    for j in range(5):
        py=-16.53+3.145*j
        for base in (0,4.14):
            m.b(20.43,py,base+1.86,.254,3.133,3.728,"walnut",True)
            for dy in (-1.537,1.537):m.b(20.03,py+dy,base+1.86,.709,.093,3.731,"oak")
            for i in range(8):
                h=base+.116+i*.492
                m.b(20.026,py,h,.71,3.01,.075,"oak")
                if i<7:m.books(20.008,py,h+.038,3.)
            m.b(19.71,py,base+3.528,.097,2.91,.034,"lamp")
    m.b(17.605,-10.16,3.942,6.09,16.04,.396,"walnut",True)
    m.b(14.523,-10.16,3.972,.172,16.11,.125,"brass")
    m.b(14.526,-10.16,3.771,.148,16.11,.04,"lamp")
    for i in range(25):
        m.b(14.62,-17.88+i*.64,4.715,.047,.055,1.15,"bronze")
    m.hit(14.62,-10.16,4.73,.122,15.93,1.19)
    for h in (4.46,5.24):
        m.strip((14.62,-18.12,h),(14.62,-2.21,h),.059,"brass")
    for j in range(24):
        m.b(17.443,-25.7+.32*j,.1725*(j+1)-.109,2.46,.32,.218,"walnut",True)
        m.b(17.443,-25.84+.32*j,.1725*(j+1),2.41,.04,.009,"brass")
    for sx in (16.265,18.621):
        m.strip((sx,-25.86,1.164),(sx,-18.19,5.26),.054,"brass")
        for j in range(12):
            m.b(sx,-25.70+j*.64,.1725*(2*j+1)+.51,.066,.057,1.169,"bronze",True)
    for h in (0,4.14):
        for py in (-14.83,-10.49,-6.15):
            m.table(16.76,py,h,2.35)
            m.chair(16.,py,h,-1)
            m.chair(17.58,py,h,1)
            shade(m,16.76,py+.813,h+.812)
    plaque(m,13.86,-1.979,7.29,"L02   子午仪",5.96,"aqua",height=1.16)
    return m



def tea_gallery(m):
    """Window-side growing troughs and working pantry below the tea gallery."""
    for x,s in ((3.64,1),(18.46,-1)):
        for i in range(4):
            y=-16.47+4.21*i
            for dy in (-1.02,0,1.02):
                for dx,w,d,h,finish in ((1.029,.05,.96,.547,"bronze"),(1.059,.027,.903,.498,"jade"),
                                        (1.077,.021,.793,.406,"sea")):
                    m.arch(x+s*dx,y+dy,.418,w,d,h,.072,finish)
                for dz in (-.186,.186):
                    for off in (-.386,.386):
                        m.strip((x+1.078*s,y+dy+off,.418+dz),(x+1.101*s,y+dy+off,.418+dz),.016,"brass")
            m.strip((x+1.125*s,y-1.64,.151),(x+1.125*s,y+1.64,.151),.043,"bronze")
            for dy in (-1.41,1.41):
                u,v=x+1.12*s,y+dy
                path=[(u,v,.153),(u,v,.893)]+[(u+s*.145*(cos(t*pi/12)-1),v,.893+.145*sin(t*pi/12)) for t in range(1,7)]+[(x+.634*s,v,1.038)]
                m.tube(path,.029,"copper")
                for h in (.278,.741,.872):
                    m.strip((u,v,h),(u,v,h+.059),.052,"brass")
                m.hoop(u+s*.092,v,.729,.107,.011,"wine",pi/2,24)
                m.strip((u,v,.729),(u+s*.115,v,.729),.028,"bronze")
    # The long sill directly behind the island reads as a working pantry.
    for i in range(6):
        x=14.116+i*1.143
        for z in (1.226,1.772,2.322,2.858):
            m.b(x,-2.013,z,1.149,.494,.046,"oak")
            m.b(x,-2.214,z-.03,1.133,.053,.023,"lamp")
            for k in range(3):
                pot=x+(k-1)*.339
                profile=[(.03,.082),(.057,.087),(.147,.132),(.221,.119),(.243,.083),(.309,.075),(.323,.081)]
                m.cylinder(pot,-2.108,[(z+h,r) for h,r in profile],m.r.choice(("ceramic","sea","clay","jade")),20)
        m.b(x-.56,-2.034,2.079,.061,.474,1.824,"cedar")
    # Compact citrus presses, decanters and linen stacks, clear of the service gate.
    for a in (1.52,2.128,3.379,4.578,5.347):
        x,y=11.55+2.461*cos(a),-9.97+2.461*sin(a)
        m.cylinder(x,y,[(1.149,.108),(1.172,.135),(1.219,.144),(1.436,.133),(1.52,.089),(1.582,.086),(1.603,.098)],"saffron",40)
        for z,r in ((1.177,.138),(1.457,.133),(1.606,.094)):
            m.hoop(x,y,z,r,.009,"brass",segments=40)
        m.tube([(x,y+.102,1.51),(x,y+.226,1.469),(x,y+.219,1.251),(x,y+.124,1.237)],.014,"bronze")
        m.cylinder(x,y,[(1.601,.074),(1.609,.085),(1.636,.083)],"oak",28)
        for k in range(3):
            m.b(x-.339*cos(a),y-.339*sin(a),1.169+.038*k,.256,.32,.04,"cotton" if k!=1 else "ivy",False,.017,a)
    for i in range(3):
        for j in range(i+1):
            for s in (-1,1):
                for t in (-1,1):
                    u,v=6.1+s*.396,-15.87+.93*i+t*.34
                    m.b(u,v,.38*j+.172,.077,.077,.354,"walnut")
                    for k in range(3):
                        m.strip((u,v,.38*j+.09+k*.114),(u+s*.081,v,.38*j+.09+k*.114),.012,"bronze",8)
    # Narrow transoms between the brass rails break sunlight into short spans.
    for j in range(12):
        m.b(.893,-18.554+j*1.444,5.38,.091,.068,9.59,"bronze")
    for z in (2.91,7.86):
        m.b(.893,-10.615,z,.102,16.813,.115,"sea")


def roof_grid(m):
    # A real light well between the vault ribs. Leave the suspended garden
    # tie rods attached above the glazing.
    for j in range(17):
        y=2.51+j*1.3575
        m.b(-6.894,y,9.992,5.221,.083,.084,"bronze")
        if j==16:continue
        for i in range(5):
            x=-9.09+i*1.084
            m.b(x,y+.679,10.136,1.062,1.333,.084,"ice" if (i+j)%6 else "milk")
    for i in range(6):
        m.b(-9.632+i*1.084,13.366,9.932,.095,21.751,.138,"chalk")
    for z in (2.407,6.23):
        m.b(-2.511,13.362,z,.096,21.688,.073,"bronze")
    for j in range(8):
        m.b(-2.539,3.869+j*2.715,4.044,.082,.074,7.411,"bronze")


def timber_seat(m,x,y):
    # Face the track. Individual slats rest on a bent bronze frame.
    for r in (1.488,1.974):
        arc(m,x,y,r,r+.079,.386,.091,-.896,1.792,"bronze",52)
    for t in range(38):
        a=-.884+t*1.768/37
        m.b(x+1.785*cos(a),y+1.785*sin(a),.506,.623,.078,.081,"oak" if t%4 else "cedar",False,.015,a)
        m.b(x+1.535*cos(a),y+1.535*sin(a),.786,.097,.066,.546,"walnut" if t%3 else "oak",False,.016,a)
        if t%9==1:
            for r in (1.576,1.982):
                m.b(x+r*cos(a),y+r*sin(a),.213,.071,.075,.423,"brass",False,.012,a)
            m.hit(x+1.758*cos(a),y+1.758*sin(a),.273,.644,.794,.541)
    arc(m,x,y,1.458,1.601,1.051,.054,-.913,1.826,"walnut",62)



def fruit_lanterns():
    """Tea stair, return gallery and lower bar fittings."""
    m=Model(1673)
    UpperGardens.tea_deck(m,plaque)
    # A station sign hung from a cantilever, facing passengers returning to the tram.
    plaque(m,6.43,-16.664,3.919,"L03   果庭",4.133,"lemon",1,"y",.993)
    for x in (4.921,7.93):
        m.strip((x,-16.664,4.298),(x,-16.664,4.941),.041,"bronze")
        m.strip((x,-16.664,4.941),(x,-18.931,4.941),.057,"brass")
        m.strip((x,-18.931,4.941),(x,-18.931,5.68),.057,"bronze")
    for a in (1.52,2.128,3.379,4.578,5.347):
        x,y=11.55+2.461*cos(a),-9.97+2.461*sin(a)
        for z,r,h,mat in ((1.148,.126,.054,"copper"),(1.458,.127,.027,"bronze"),(1.562,.097,.054,"sea")):
            m.cylinder(x,y,[(z,r),(z+h*.2,r+.019),(z+h,r+.013)],mat,32)
        m.cylinder(x,y,[(1.631,.033),(1.669,.021),(1.702,.058),(1.725,.041)],"bronze",20)
        for k in range(18):
            f=k*tau/18
            m.strip((x+.141*cos(f),y+.141*sin(f),1.197),(x+.132*cos(f),y+.132*sin(f),1.466),.004,"brass",5)
    return m


def fanlight():
    """Radial transoms in the end window and open trellises behind the magnolias."""
    m=Model(816)
    b=m.b
    x,y,z=-6.896,24.194,4.961
    for radius,mat,d in ((4.139,"sea",.151),(3.964,"brass",.042),(3.639,"bronze",.036),
                          (2.735,"bronze",.067),(1.186,"sea",.108),(1.046,"brass",.037)):
        m.tube([(x+radius*cos(k*pi/48),y,z+radius*sin(k*pi/48)) for k in range(49)],d,mat,8)
        for s in (-1,1):
            b(x+s*radius,y,2.893,2*d,2*d,4.232,mat)
    for k in range(13):
        a=k*pi/12
        m.strip((x+1.089*cos(a),y,z+1.089*sin(a)),(x+4.085*cos(a),y,z+4.085*sin(a)),.042,"bronze")
    for h in (1.619,3.091,4.966):
        b(x,y,h,8.37,.138,.098,"sea")
        b(x,y-.064,h+.039,8.36,.035,.021,"brass")
    for i in range(4):
        v=5.227+5.43*i
        for h in (1.89,3.91,5.919):
            b(-11.147,v,h,.184,5.376,.169,"sea")
            b(-11.035,v,h,.067,5.391,.073,"brass")
        for j in range(8):
            b(-11.094,v+(j-3.5)*.671,3.931,.067,.065,6.97,"bronze")
        for s in (-1,1):
            m.sconce(-10.931,v+s*2.139,3.136,1)
    return m


def orchard():
    m=deck(Model(517),"paving","jade")
    tea_gallery(m)
    # Cloth screens sag across each bay to diffuse the light from the roof.
    for j in range(6):
        y=-18.65+j*3.21
        def sail(u,v):
            return (2.26+u*17.9,y+v*3.,11.62-1.29*sin(pi*u)-.59*sin(pi*v)+.068*sin(tau*u*16)*sin(v*pi))
        m.patch(74,10,sail,"cotton",17.9,3.)
        for t in (0,1):
            m.tube([sail(k/40,t) for k in range(41)],.04,"rope")
            m.strip((2.18,y+3*t,11.62),(2.18,y+3*t,12.69),.029,"brass")
            m.strip((20.13,y+3*t,11.62),(20.13,y+3*t,12.69),.029,"brass")
    for x in (3.64,18.46):
        for i in range(4):
            y=-16.47+4.21*i
            m.curved(x,y,.413,2.05,3.69,.829,.341,"sea",True)
            m.curved(x,y,.83,2.11,3.746,.143,.39,"brass")
            m.curved(x,y,.904,1.92,3.59,.077,.34,"bark")
            for j in range(9):
                m.leafy(x+.71*(-1)**j,y-1.44+.354*j,.939,.487,.51,n=11)
            for s in (-1,1):
                for h in (.221,.578):
                    m.strip((x+s*1.055,y-1.346,h),(x+s*1.055,y+1.346,h),.029,"copper")
                for dy in (-1.,.99):m.b(x+s*1.055,y+dy,.36,.093,.097,.486,"bronze")
    # Fluted, glazed juice bar wrapping a kumquat island.
    x,y=11.55,-9.97
    plinth(m,x,y,1.008,0,.941,"garden")
    for r0,r1,h,t,mat in [(2.06,2.69,0,.146,"bronze"),(2.18,2.62,.14,.87,"ceramic"),
                            (1.9,2.84,1.,.117,"walnut"),(1.88,2.85,1.116,.031,"brass")]:
        arc(m,x,y,r0,r1,h,t,.359,tau-.718,mat,112)
    # True grout joints and alternating glazed tiles on the drum.
    for i in range(53):
        a=.359+(tau-.718)*i/53
        for j in range(4):
            arc(m,x,y,2.618,2.65,.152+.21*j,.205,a+.001,(tau-.718)/53-.002,
                "ceramic" if (i+7*j)%11 else "porcelain",3)
        m.hit(x+2.41*cos(a+.052),y+2.41*sin(a+.052),.56,.62,.59,1.119)
    arc(m,x,y,2.799,2.852,1.017,.123,.359,tau-.718,"copper",192)
    for i in range(9):
        a=i*.616+.613
        u,v=x+2.43*cos(a),y+2.43*sin(a)
        if i%3:
            m.cup(u,v,1.15,.081,"sea" if i%2 else "ceramic")
            m.cup(u-.21*sin(a),v+.21*cos(a),1.15,.073)
        else:
            m.cylinder(u,v,[(1.15,.156),(1.27,.28),(1.33,.326),(1.34,.31),(1.25,.22)],"porcelain",36)
            for k in range(9):
                globe(m,u+.21*cos(k*.698),v+.21*sin(k*.698),1.342,.079,"lemon" if k%3 else "saffron",14)
            for k in range(4):
                globe(m,u+.091*cos(k*1.57),v+.091*sin(k*1.57),1.458,.082,"saffron",16)
        pendant(m,u,v,3.46,10.92,.332)
    m.hoop(x,y,3.93,2.43,.063,"brass",segments=120)
    for i in range(3):
        u,v=6.1,-15.87+.93*i
        for j in range(i+1):
            h=.38*j
            m.b(u,v,h+.017,.922,.802,.036,"walnut",True)
            for s in (-1,1):
                for k in range(3):
                    m.b(u+.451*s,v,h+.09+k*.114,.04,.802,.092,"oak")
                    m.b(u,v+.39*s,h+.09+k*.114,.941,.04,.092,"cedar")
        m.hit(u,v,h*.5+.182,.93,.811,h+.367)
        for k in range(20):
            globe(m,u+(k%5-2)*.16,v+(k//5-1.5)*.177,h+m.r.uniform(.284,.356),.083,"saffron" if i else "lemon",14)
    plaque(m,6.94,-1.962,4.18,"L03   果庭",5.56,"lemon",height=1.12)
    return m


def basin(tidal):
    m=deck(Model(739),"paving" if tidal else "planks","aqua" if tidal else "blush",True)
    x,y,r=10.6,-10.294,5.64
    z=.667 if tidal else .206
    plinth(m,x,y,r,0,z-.055,"navy")
    arc(m,x,y,r-.12,r+.215,.002,z+.082,0,tau,"sea" if tidal else "walnut",140)
    arc(m,x,y,r-.142,r+.25,z+.073,.049,0,tau,"brass",140)
    if tidal:
        for j in range(64):
            a=tau*j/64
            m.hit(x+(r+.053)*cos(a),y+(r+.053)*sin(a),.56,.423,.428,1.12)
        for h in (.814,1.09):
            m.hoop(x,y,h,r+.08,.042,"bronze",segments=128)
        for k in range(42):
            a=k*tau/42
            m.b(x+(r+.08)*cos(a),y+(r+.08)*sin(a),.87,.05,.05,.449,"bronze")
    else:
        arc(m,x,y,r-.18,r+.446,.303,.061,0,tau,"oak",128)
    # Curved wood path follows the pool.
    for i in range(150):
        arc(m,x,y,r+.236,r+2.181,.003,.037,i*tau/150,tau/150-.00065,"planks",2)
    m.hoop(x,y,.038,r+2.181,.023,"brass",segments=144)
    return m


def pool_water(tidal):
    m=Model()
    # Horizontal sheet with continuous UV1, reflecting in its own tangent plane.
    x,y,r,h=10.6,-10.294,5.55,.667 if tidal else .206
    m.vertices.append((x,y,h))
    for k in range(160):
        a=k*tau/160
        m.vertices.append((x+r*cos(a),y+r*sin(a),h))
    for k in range(160):
        indices=[0,k+1,1+(k+1)%160]
        m.uv_face(indices,"water",[m.vertices[i][:2] for i in indices])
    return m


def spill():
    m=Model()
    def curtain(u,v):
        a=tau*u
        r=2.454+.339*v+.019*sin(114*a)*v
        return (11.5+r*cos(a),-8.83+r*sin(a),1.576-.934*v*v)
    m.patch(256,12,curtain,"water",15.42,.933)
    return m


def island(m,x,y,h,r,petals):
    m.cylinder(x,y,[(h-.12,r),(h+.14,r*.94),(h+.26,.7*r),(h+.31,.31*r)],"mossstone",32)
    for i in range(12):
        a=i*2.4
        u,v=x+r*.76*cos(a),y+r*.76*sin(a)
        m.leafy(u,v,h+.157,.49,.72,"fern",n=8)
        if i%2:
            tip=(u+.143*cos(a),v+.143*sin(a),h+m.r.uniform(.78,1.344))
            m.strip((u,v,h+.16),tip,.013,"kelp",5)
            m.blossom(tip,m.r.uniform(.076,.158),petals)
        else:
            for j in range(3):
                m.leaf((u,v,h+.13),a+.59*j,.246,.031,m.r.uniform(.7,1.513),"sage")


def tidal_pool():
    m=walls(Model(433))
    z=.667
    for x,y,r,h in [(11.5,-8.83,2.38,1.549),(11.5,-8.83,1.05,1.783)]:
        plinth(m,x,y,r,.671,h-.671,"jade",False)
        m.hoop(x,y,h,r,.083,"copper",segments=104)
        m.cylinder(x,y,[(h,r),(h+.022,r)],"ice",96)
    for x,y,r,h in [(11.5,-8.83,.91,1.791),(7.11,-12.244,1.18,z),(8.393,-7,.91,z),
                    (12.73,-13.81,.76,z),(14.78,-11.31,.78,z),(9.84,-14.86,.59,z)]:
        island(m,x,y,h,r,"blush" if x>12 else "porcelain")
    # Return manifolds behind an inset service bench.
    for j in range(5):
        y=-16.35+j*3.17
        m.b(20.45,y,2.86,.345,3.14,5.93,"navy",True,.06)
        m.b(19.79,y,1.15,.828,3.131,2.41,"sea",True,.049)
        m.b(19.79,y,2.395,.941,3.14,.091,"brass")
        for s in (-1,1):
            v=y+.706*s
            m.strip((19.6,v,2.38),(19.6,v,7.59),.159,"bronze",18)
            for h in (2.54,2.68,4.91,5.03,6.46):
                m.strip((19.6,v,h),(19.6,v,h+.079),.229,"hull",20)
            m.strip((19.6,v,3.255),(19.024,v,3.255),.072,"bronze")
            m.hoop(19.024,v,3.255,.384,.045,"copper",pi/2,36)
            for a in range(6):
                m.strip((19.024,v,3.255),(19.024,v+.369*cos(a*pi/3),3.255+.369*sin(a*pi/3)),.024,"copper")
        m.b(19.285,y,1.592,.176,2.13,.841,"hull",False,.048)
        for k in range(8):
            m.b(19.189,y-.885+k*.252,1.573,.034,.126,.193+.273*sin(k+3*j)**2,"aqua" if k%3 else "lamp")
    # A light curved pedestrian bridge over the settling basin.
    def bridge(t):
        return (1.21+19.65*t,-4.449-1.61*sin(pi*t),4.17+.572*sin(pi*t))
    for k in range(44):
        p,q=bridge(k/44),bridge((k+1)/44)
        m.beam(p,q,1.741,.239,"oak",.019)
        for side in (-1,1):
            for h in (-.14,.64,1.29):
                a,b=[(u,v+side*.812,w+h) for u,v,w in (p,q)]
                m.strip(a,b,.056 if h>0 else .142,"bronze" if h>0 else "sea")
            if not k%2:m.b(p[0],p[1]+.812*side,p[2]+.69,.052,.051,1.213,"brass")
        if k in (2,40):
            m.b(p[0],p[1],2.01,.314,1.14,4.46,"sea",True,.074)
    for x in (4.,10.,16.):
        m.b(x,-10.,13.53,5.99,20.09,.219,"ice")
    plaque(m,10.915,-7.004,4.991,"L04   潮池",4.98,"aqua",height=1.03)
    return m


def stillwater():
    m=walls(Model(554))
    x,y,z=10.6,-10.294,.206
    island(m,9.24,-9.619,z,1.63,"blush")
    # A crescent of books, cosy upholstered window seats and table lamps.
    for start,span in [(-1.04,2.10),(pi-.421,.842)]:
        # Flare the west end clear of the straight approach from the stair.
        x=10.6 if start<0 else 10.37
        n=round(span*5)
        for r,h,t,kind in [(7.66,.43,.119,"walnut"),(8.31,1.26,.097,"oak"),(7.67,.016,.398,"cedar")]:
            arc(m,x,y,r,r+.821,h,t,start,span,kind,64)
        for h in (.12,.493,.877):
            arc(m,x,y,8.312,8.937,h,.051,start,span,"walnut",64)
            for j in range(n*14):
                a=start+(j+.5)*span/(n*14)
                h0=m.r.uniform(.22,.32)
                m.b(x+8.517*cos(a),y+8.517*sin(a),h+.053+h0/2,.247,8.31*span/(n*14)-.011,h0,
                    m.r.choice(("indigo","oak","paper","linen","wine","navy","clay")),False,0,a)
        for j in range(n):
            a=start+(j+.5)*span/n
            u,v=cos(a),sin(a)
            m.b(x+8*u,y+8*v,.571,.704,7.697*span/n,.144,"quilt",False,.073,a)
            m.b(x+8.246*u,y+8.246*v,.832,.135,7.846*span/n,.546,"indigo",False,.064,a)
            if j%2==0:shade(m,x+8.47*u,y+8.47*v,1.364)
        for j in range(n*4):
            a=start+(j+.5)*span/(n*4)
            m.hit(x+8.18*cos(a),y+8.18*sin(a),.62,.913,.753,1.24)
    for j in range(10):
        m.b(11.19,-19.37+2.02*j,13.17,18.44,2.016,.317,"walnut")
        m.b(11.19,-19.37+2.02*j,12.998,18.46,.043,.058,"lamp")
    plaque(m,6.94,-1.962,4.09,"L05   静湾",5.56,"blush",height=1.13)
    return m


def platform():
    # North extension of the Crossline platform. Local x=0 is the track centre.
    m=Model(731)
    roof_grid(m)
    b=m.b
    b(-6.896,13.411,-.185,9.072,22.178,.37,"paving",True)
    for i in range(5):
        y=2.51+5.43*i
        for x,s in ((-11.16,1),(-2.621,-1)):
            # Vault ribs spring above the continuous train-side glazing.
            for w,r,kind in ((.27,2.23,"hull"),(.231,2.19,"chalk"),(.092,2.056,"plaster")):
                def curve(t):
                    return (x+s*(2.23-r*cos(t)),y,7.73+r*sin(t))
                p=[(x+s*(2.23-r),y,0)]+[curve(j*pi/28) for j in range(15)]
                m.rings([[(a-w,c-w,d),(a+w,c-w,d),(a+w,c+w,d),(a-w,c+w,d)] if j==0 else
                    [(a+sx*w*cos((j-1)*pi/28),c+sy*w*(1 if kind=="hull" else 1.29 if kind=="chalk" else 3.38),
                      d-s*sx*w*sin((j-1)*pi/28)) for sx,sy in [(-1,-1),(1,-1),(1,1),(-1,1)]]
                    for j,(a,c,d) in enumerate(p)],kind,True)
            b(x,y,3.85,.48,.512,7.71,"chalk",True,.033)
            m.arch(x+s*.233,y,5.45,.087,.343,2.21,.154,"hull")
            for h in (1.04,3.19,7.32,7.538):
                b(x,y,h,.522,.562,.103,"sea" if h<2 else "saffron")
        b(-6.89,y,9.951,4.476,.57,.47,"chalk")
        b(-6.89,y,9.696,4.471,.135,.076,"milk")
    for x in (-11.226,-2.483):
        b(x,13.44,.235,.25,21.998,.47,"sea",True)
        for z in (.524,1.081,4.502,7.643):
            m.strip((x,2.28,z),(x,24.466,z),.068,"brass" if z<2 else "hull")
    b(-6.86,24.363,.433,9.011,.27,.891,"sea",True)
    b(-6.91,24.25,1.011,8.93,.13,.117,"oak")
    for x in (-3.606,-3.724,-7.03):
        b(x,13.19,.009,.069,21.98,.015,"saffron" if x>-4 else "brass")
    for j in range(3):
        for k in range(9):
            b(-5.46,4.86+7.5*j+k*.196,.01,2.31,.143,.014,"chalk")
    # Latticed clock loft at the mouth of the tall waiting room.
    # The original transverse vestibule and its call panel stay open below.
    b(-6.889,2.51,6.81,8.472,.282,6.068,"sea")
    for i in range(17):
        x=-10.873+.498*i
        b(x,2.683,6.779,.419,.152,5.649,"walnut",False,.036)
        b(x,2.781,6.673,.092,.09,5.401,"cedar")
    for z in (3.812,4.164,8.99):
        b(-6.886,2.798,z,8.33,.303,.141,"bronze")
        b(-6.887,2.961,z-.077,8.25,.053,.041,"lamp")
    for x in (-8.76,-5.08):
        b(x,3.077,3.605,.046,.046,.806,"brass")
    for r,h,mat in [(1.409,2.984,"brass"),(1.328,3.061,"ink")]:
        m.strip((-6.896,2.734,6.309),(-6.896,h,6.309),r,mat,64)
    for i in range(60):
        a=tau*i/60
        def dial(r,d):
            return -6.896+r*sin(a),3.091+d,6.309+r*cos(a)
        m.strip(dial(1.039 if i%5==0 else 1.177,0),dial(1.25,0),.026 if i%5==0 else .014,"glint",6)
    for u,h in ((.62,.41),(-.922,.512)):
        m.strip((-6.896,3.141,6.309),(-6.896+u,3.141,6.309+h),.046,"saffron")
    for i in range(5):
        y=2.51+5.43*i
        b(.14,y,5.027,5.677,.44,.74,"sea",False,.103)
        b(.14,y,4.746,5.74,.487,.088,"saffron")
        b(.14,y,4.644,4.33,.17,.062,"milk")
        b(2.727,y,2.716,.382,.485,5.566,"chalk",False,.052)
        b(2.71,y,2.06,.424,.537,.197,"brass")
        if i==4:break
        for j in range(7):
            x=-2.06+.753*j
            b(x,y+2.715,5.138,.724,5.401,.15,"hull" if j%3 else "bronze")
        for x in (-2.36,-.855,1.91):
            b(x,y+2.715,4.924,.109,5.38,.22,"bronze")
            b(x,y+2.715,4.793,.095,5.09,.055,"lamp")
    # A narrow rack displays the line colours on the glazed side.
    for n in range(8):
        u=-2.495
        y=3.841+2.715*n
        b(u,y,.278,.236,2.596,.364,"hull")
        b(u-.123,y,.291,.034,2.376,.076,"glint")
    # Brass trim and illuminated route strip on the platform side of the call post.
    b(-6.60,2.071,1.173,.703,.053,1.407,"bronze",False,.026)
    b(-6.60,2.119,1.183,.618,.052,1.315,"sea",False,.026)
    for h in (1.12,1.24,1.36):
        b(-6.6,2.158,h,.41,.023,.014,"glint")
    return m


def conservatory():
    m=Model(768)
    for i in range(3):
        y=UpperGardens.BAYS[i]
        plinth(m,-9.23,y,1.48,0,.59,"ceramic")
        m.hoop(-9.23,y,.585,1.471,.043,"brass",segments=64)
        timber_seat(m,-9.23,y)
        m.hoop(-9.23,y,.067,1.493,.064,"bronze",segments=84)
        m.cylinder(-9.23,y,[(.58,1.396),(.617,1.39)],"garden",72)
    UpperGardens.sky_stair(m,plaque)
    plaque(m,-6.92,3.17,3.063,"A   玻璃花园",4.73,"aqua",1)
    plaque(m,-6.92,3.01,3.063,"A   玻璃花园",4.73,"aqua")
    return m


def ceramic_market():
    m=Model(361)
    for i in range(3):
        x,y=-8.98,6.09+7.29*i
        # Profile made from individual fired staves, with hairline grout joints.
        shape=[(2.696,1.931),(2.91,1.941),(3.12,1.772),(3.43,1.427),(3.94,1.103),
               (4.46,.875),(5.17,.782),(6.82,.758),(7.046,.762)]
        for k in range(52):
            a=k*tau/52
            edge=[]
            for h,r in shape:
                edge.append([(x+(r+t)*cos(a+d),y+(r+t)*sin(a+d),h)
                             for d,t in ((.003,-.11),(.003,0),(.059,.027),(.117,0),(.117,-.11))])
            m.rings(edge,"clay" if k%9 else "copper",True)
        for h,r in ((2.644,1.92),(2.95,1.929),(4.491,.877),(6.81,.809),(7.036,.827)):
            m.hoop(x,y,h,r,.059,"brass",segments=72)
        m.cylinder(x,y,[(2.612,1.964),(2.929,1.976)],"bronze",72)
        m.cylinder(x,y,[(6.955,.728),(9.866,.726)],"hull",40)
        m.hoop(x,y,2.599,1.672,.071,"lamp",segments=64)
        for z,r,mat in ((0,1.926,"bronze"),(.136,1.861,"clay"),(.908,2.0,"walnut"),(1.023,1.971,"brass")):
            plinth(m,x,y,r,z,.79 if mat=="clay" else .135,mat,z==.136)
        m.cylinder(x,y,[(1.157,.681),(1.192,.726),(1.466,.787),(1.481,.717)],"copper",48)
        m.cylinder(x,y,[(1.482,.708),(1.492,.705)],"honey",48)
        for j in range(12):
            a=j*.321-1.75
            u,v=x+1.53*cos(a),y+1.53*sin(a)
            for k in range(1+(j+i)%4):
                h=1.16+k*.044
                m.cylinder(u,v,[(h,.083),(h+.055,.144),(h+.142,.19),(h+.152,.179),(h+.094,.139),(h+.042,.064)],
                           ("jade","navy","porcelain","ceramic")[j%4],28)
                m.hoop(u,v,h+.14,.19,.007,"brass" if j%2 else "navy",segments=30)
            if j%4==1:
                m.strip((u-.023,v,h+.067),(u+.074,v+.085,h+.365),.008,"walnut")
                m.strip((u-.068,v,h+.067),(u+.104,v+.045,h+.359),.008,"walnut")
        for a in (-1.12,-.55,0,.55,1.12):
            u,v=x+2.452*cos(a),y+2.452*sin(a)
            m.cylinder(u,v,[(0,.238),(.069,.236),(.11,.075),(.522,.092),(.57,.287),(.666,.319)],"walnut")
            m.hoop(u,v,.211,.24,.024,"brass")
            m.hit(u,v,.32,.49,.52,.653)
        if i<2:
            m.b(-10.718,y+3.61,1.651,.36,2.946,3.462,"walnut",True)
            for k in range(6):
                z=.405+.47*k
                m.b(-10.329,y+3.61,z,.596,2.935,.056,"oak")
                for j in range(6):
                    m.cylinder(-10.325,y+2.42+j*.47,[(z+.031,.095),(z+.127,.173),(z+.257,.164),(z+.296,.09),(z+.344,.105)],
                               m.r.choice(("navy","sea","ceramic","paper")),20)
    plaque(m,-6.92,3.17,3.063,"B   窑市",4.449,"aqua",1)
    plaque(m,-6.92,3.01,3.063,"B   窑市",4.449,"aqua")
    return m


def coachwork():
    m=Model(284)
    # Two split windshields. The interior and actual boarding aperture on -X stay clear.
    for s in (-1,1):
        for side in (-1,1):
            x=side*2.157
            m.b(x,4.136*s,.442,.106,5.41,.665,"sea",False,.025)
            m.b(x,4.136*s,.784,.108,5.41,.065,"saffron")
            m.b(x,4.14*s,2.803,.106,5.445,.485,"ceramic",False,.032)
            for j in range(4):
                y=s*(1.47+j*1.766)
                m.b(x,y,1.63,.115,.134,1.91,"chalk",False,.034)
                for h in (.907,2.458):m.b(x,y,h,.145,.139,.059,"brass")
            for h in (.201,.854,2.523):
                m.strip((x,1.452*s,h),(x,6.832*s,h),.034,"bronze")
        def band(h,d,mat):
            p=[]
            for i in range(65):
                a=pi*i/64
                x=2.182*cos(a)
                y=s*(6.846+.739*sin(a))
                p.append([(x,y,h),(x,y,h+d),(x*.972,y-s*.09,h+d),(x*.972,y-s*.09,h)])
            m.rings(p,mat,True)
        for h,d,mat in ((-.197,.218,"hull"),(.02,.812,"sea"),(.83,.085,"saffron"),(.917,.295,"ceramic"),(2.471,.616,"ceramic"),(3.064,.13,"hull")):
            band(h,d,mat)
        for u in (-1,1):
            for x in (u*1.36,u*1.073):
                y=s*(6.85+.745*sqrt(1-(x/2.18)**2))
                for length,r,mat in ((.17,.135,"brass"),(.194,.102,"lamp")):
                    m.strip((x,y-.081*s,.551),(x,y+s*length,.551),r,mat,28)
            for x in (u*1.927,u*.037):
                m.strip((x,s*(6.85+.74*sqrt(1-(x/2.18)**2)),1.161),(x,s*6.911,2.567),.072,"ink")
        m.b(0,s*7.429,-.011,.84,.598,.289,"basalt",False,.038)
        m.b(0,s*7.86,-.046,.526,.349,.213,"hull",False,.028)
        m.b(0,s*7.262,3.046,1.925,.77,.235,"ceramic",False,.093)
        plaque(m,0,s*7.632,2.834,"A   CROSSLINE   B",1.875,"saffron",s,"y",.392)
        for u in (-1,1):
            for i in range(4):
                m.b(.456*u,s*7.609,.377+i*.089,.472,.044,.021,"bronze")
            m.b(1.446*u,s*7.428,2.748,.411,.064,.151,"lamp",False,.039)
            m.strip((u*.306,s*7.527,1.24),(u*1.541,s*7.261,1.281),.026,"hull")
            m.strip((u*.628,s*7.523,1.09),(u*.996,s*7.401,1.27),.029,"bronze")
    for x in (-1.41,1.41):
        m.b(x,0,2.919,.236,12.966,.074,"milk")
        for y in (-5.87,-3.84,3.84,5.87):
            for h in (.65,.76):
                m.b(x if x>0 else -1.825,y,h,.614 if x>0 else .069,1.768,.107,"oak" if h<.7 else "sand",False,.03)
    for x in (-.96,.96):
        m.strip((x,-6.62,2.677),(x,6.62,2.677),.036,"brass")
        for i in range(12):
            y=-6.06+i*1.103
            m.strip((x,y,2.981),(x,y,2.66),.019,"bronze")
            if abs(y)>1.6:
                m.strip((x,y,2.66),(x,y,2.402),.023,"walnut")
                m.hoop(x,y,2.299,.116,.014,"brass",pi/2,24)
    return m


def lanterns():
    m=Model(564)
    # Housing overlooks the existing tea shop and lift. Retain the two
    # radial pedestrian routes at y=0 and y=-4.6 beneath the upper decks.
    for side in (-1,1):
        edge=4+side*11.73
        wall=edge+side*.51
        for level in range(3):
            base=4.15+level*3.506
            m.b(65.04,edge-side*1.594,base,26.11,4.26,.301,"walnut",True)
            m.b(65.04,edge-side*3.734,base,26.11,.106,.116,"brass")
            m.b(65.04,edge-side*3.721,base-.157,26.09,.084,.038,"lamp")
            m.b(65.04,wall,base+1.86,26.12,.316,3.56,"chalk")
            for h in (.754,1.36):
                m.strip((52.,edge-side*3.645,base+h),(78.,edge-side*3.645,base+h),.045,"brass")
            for j in range(26):
                m.b(52.33+j*1.013,edge-side*3.645,base+.696,.058,.058,1.302,"bronze")
            for k in range(5):
                x=54.567+k*5.196
                m.b(x-1.21,wall-side*.205,base+1.394,1.449,.189,2.49,"walnut",False,.062)
                m.b(x-1.72,wall-side*.342,base+1.158,.105,.147,.294,"brass",False,.029)
                m.b(x+.912,wall-side*.21,base+1.749,2.389,.196,1.696,"sea",False,.055)
                m.b(x+.912,wall-side*.32,base+1.745,2.212,.054,1.53,
                    "lamp" if (k+level+side)%4 else "indigo")
                for dx in (.179,.896,1.613):
                    m.b(x+dx,wall-side*.38,base+1.745,.076,.08,1.521,"oak")
                m.b(x+.912,wall-side*.423,base+.914,2.54,.403,.156,"oak")
                m.b(x-2.39,edge-side*1.59,base+1.76,.229,.197,3.624,"sea",False,.03)
                if (k+level)%3==0:
                    m.b(x,edge-side*3.674,base+.899,1.428,.175,1.087,"quilt" if k else "blush",False,.068)
                    for dx in (-.51,.51):m.b(x+dx,edge-side*3.674,base+.883,.066,.181,1.044,"piping")
                elif level<2:
                    m.curved(x,edge-side*3.329,base+.405,1.744,.453,.544,.125,"ceramic")
                    for dx in (-.58,0,.58):m.leafy(x+dx,edge-side*3.29,base+.64,.436,.692,n=12)
    for x in (52.48,77.316):
        for y in (-7.56,15.55):
            m.b(x,y,7.22,.712,.762,14.81,"sea",True,.091)
            for h in (3.56,3.89,8.247,10.64):m.b(x,y,h,.731,.793,.092,"saffron")
    for z in (4.148,11.16):
        m.b(53.26,4.,z,2.258,16.422,.287,"walnut",True)
        for x in (52.23,54.3):
            m.b(x,4.,z+.784,.093,16.42,.071,"brass")
            m.b(x,4.,z+1.31,.104,16.42,.094,"oak")
            for j in range(18):m.b(x,-3.938+j*.922,z+.711,.051,.054,1.139,"bronze")
    m.b(65,4.,15.61,27.61,26.97,.246,"hull")
    for i in range(40):
        a=i*.264
        t=i/39
        r=1.76+4.933*t
        x,y=65.78+r*cos(a),3.61+r*sin(a)
        z=4.26+t*9.41
        radius=.263+.109*cos(a*1.27)**2
        h=.754+.281*sin(4.39*a)**2
        m.strip((x,y,z+h),(x,y,15.54),.012,"bronze",6)
        m.cylinder(x,y,[(z,radius*.84),(z+.083,radius),(z+h-.083,radius),(z+h,radius*.84)],"lamp",32)
        for j in range(10):
            m.hoop(x,y,z+.029+j*(h-.058)/9,radius*(.903 if j in (0,9) else 1.),.018 if j in (0,9) else .004,
                   "brass" if j in (0,9) else "paper",segments=28)
    for x,y in ((59.89,-2.98),(67.61,10.04),(74.3,7.05)):
        m.table(x,y,0)
        for s in (-1,1):m.chair(x+s*.719,y,0,s)
    for x,y in ((64.14,6.761),(62.19,6.712),(65.967,6.69)):
        m.cup(x,y,.979,.09)
    m.floor(50.1,79.1,-8.9,16.9,"planks",.037,.36,[((64,6.3,.4),(6.3,2.8,.7))])
    plaque(m,76.57,-2.81,3.282,"灯庭   LIFT 01",4.16,"glint",1,"x",.799)
    for x in (76.57,):
        for y in (-4.34,-1.284):m.strip((x,y,3.594),(x,y,4.164),.027,"brass")
    return m


def liner():
    """MYS-04 in the berth frame. An open run of bays exposes the keel, decks and pipe galleries."""
    m=Model(663)
    def section(y,a,inset=0):
        # Semi-elliptical nose and a shallower stern. The viewing side is -X.
        t=max(0.,(y-21.)/34.,(-y-44.)/27.)
        h=sqrt(max(.002,1.-t*t))
        return ((12.29*h-inset)*cos(a),y,6.53+(7.91*h-inset)*sin(a))
    def shell(y0,y1,a0,a1,kind,d=0):
        m.patch(4,4,lambda u,v:section(y0+(y1-y0)*v,a0+(a1-a0)*u,d),kind,(a1-a0)*9.,y1-y0)
    bays=list(range(-64,30,4))+[32,35,38,41,44,47,49,51,52.5,53.6,54.4,54.85,54.99]
    for i,(y0,y1) in enumerate(zip(bays,bays[1:])):
        # Plate joints are recessed into the structural ribs, alternating the warm ivory finishes.
        bare=-44<=y0<17
        for j in range(32):
            if bare and 4<=j<=21:continue
            a=j*tau/32
            kind="chalk" if (i+j*2)%8 else "plaster"
            if j in (0,15,16,31) or y0 in (-56,32):kind="saffron"
            if j in (2,13) and 17<=y0<51:kind="hull"
            shell(y0+.017,y1-.017,a+.0017,a+pi/16-.0017,kind)
            if kind=="hull":
                for k in range(3):
                    u=y0+(k+.17)*(y1-y0)/3
                    shell(u,u+.18*(y1-y0),a+.049,a+.15,"lamp" if (k+i)%3 else "ice",-.042)
        if bare or i%2==0:
            w=.36 if bare else .104
            q=[]
            for j in range(97):
                a=j*tau/96
                q.append([section(y0+dy,a,r) for dy,r in ((-w,.083),(w,.083),(w,.56),(-w,.56))])
            m.rings(q,"plaster" if bare else "hull",False,False)
        if bare:
            for z in (2.3,5.83,9.166):
                m.b(0,y0+2,z,16.71,4.,.27,"hull")
                m.b(-8.22,y0+2,z+.136,.236,3.92,.21,"saffron")
                m.b(-6.33,y0+2,z-.211,.207,3.43,.084,"lamp")
                m.b(-1.,y0+2,z+1.633,5.31,3.52,2.826,"plaster" if i%2 else "sea",False,.088)
                for k in range(3):
                    m.b(-3.711,y0+.8+k*1.113,z+1.82,.104,.897,.79,"lamp" if k!=i%3 else "navy",False,.042)
                m.b(-8.22,y0+.52,z+.697,.065,.067,1.2,"brass")
                m.b(-8.22,y0+2,z+1.273,.077,4.02,.08,"brass")
            m.hit(0,y0+2,5.704,15.,4.,10.4)
            m.beam((-7.79,y0,2.16),(-7.79,y0+3.94,5.69),.221,.187,"hull")
            for a in (1.06,2.42,2.606,3.404,3.841,4.215):
                m.strip(section(y0,a,.82),section(y1,a,.82),.176 if a<3 else .234,
                        "copper" if a>2 else "brass",12)
                m.strip(section(y0,a,.82),section(y0+.243,a,.82),.284,"hull",14)
        elif y1-y0>.6:
            x,_,h=section(y1,0)
            m.hit(0,(y0+y1)/2,h,1.84*x,y1-y0,1.01*x)
    # Recessed underlay behind the seams, and short banks of countersunk fasteners.
    for y in (21.,25.,29.,32.,35.,38.,41.,44.,47.,49.,51.):
        shell(y-.054,y+.054,1.61,4.519,"hull",.012)
        for j in range(18):
            a=1.666+.155*j
            m.strip(section(y+.092,a,.016),section(y+.092,a,-.043),.043,"bronze",7)
    m.strip((0,-66.,6.53),(0,-60.,6.53),5.47,"hull",40)
    m.strip((0,54.9,6.53),(0,55.,6.53),.845,"bronze",36)
    for s in (-1,1):
        for h in (4.12,8.94):
            for y,r,kind in [(-68,2.154,"bronze"),(-69.25,1.887,"hull"),(-69.36,1.566,"ink")]:
                m.strip((s*3.21,-65.,h),(s*3.21,y,h),r,kind,36)
    # Registration panels on the plated stern, a dark cockpit belt on the bow.
    plaque(m,-12.196,-49.61,6.31,"MYS   04",9.14,"saffron",-1,"x",2.351)
    for j in range(8):
        for i in range(3):
            shell(29.3+2.35*j,31.33+2.35*j,2.562+i*.088,2.639+i*.088,"navy" if i else "sea",-.144)
    # Twin red gantries, maintenance catwalks and a manipulator carrying a curved plate.
    for x in (-16.75,16.75):
        m.b(x,-6,20.81,1.117,112,1.475,"clay")
        m.b(x,-6,21.63,1.571,112,.217,"bronze")
        for j in range(19):
            y=-58.8+j*5.72
            m.b(x,y,21.011,1.17,.245,1.623,"hull")
            m.b(x,y,19.98,1.04,2.728,.084,"milk")
            # Drop the near-side web under the approach from the observation glass.
            low,high=(-7.23,-1.736) if x<0 else (-4.68,1.611)
            m.beam((x,y,low),(x,y+5.72,high),.35,.41,"hull")
            m.beam((x,y,high),(x,y+5.72,low),.35,.41,"hull")
            m.b(x,y,.5*(low+high),.396,.453,high-low,"bronze")
            for z in (low,high):
                m.b(x,y+2.86,z,.537,5.762,.341,"sea")
    for y in (-39.,-17.,28.):
        m.b(0,y,22.367,35.12,1.25,1.461,"clay")
        for k in range(2):
            x=-11.144+k*6.883
            m.b(x,y,21.421,2.71,3.397,1.26,"saffron",False,.077)
            arm=[(x,y,21.12),(x-.76,y-2.01,18.21),(x+.126,y+.315,16.622)]
            m.tube(arm,.362,"saffron",16)
            for u,v,h in arm:
                m.strip((u-.57,v,h),(u+.57,v,h),.513,"bronze",20)
            m.b(x,y,15.739,2.129,1.094,1.242,"hull")
        if y==-17.:
            m.patch(38,7,lambda u,v:(-8.+8.64*(u-.5),y+(v-.5)*6.44,15.33-1.97*(u-.5)**2),"chalk",8.64,6.44)
    return m


def yard_walk():
    m=Model(317)
    for x in (113.,177.):
        y0,y1=(-35.7,-2.61) if x<120 else (2.272,17.31)
        w=2.45 if x<120 else 2.9
        for s in (-1,1):
            # Keep a full 1 m landing strip clear of the posts on the EVA side.
            # A co-moving suit must get onto the deck before it reaches the rail.
            eva=(x==177. and s<0)
            u=175.14 if eva else x+s*(w-.069)
            for start,end in ([(y0,8.28),(11.72,y1)] if eva else [(y0,y1)]):
                m.strip((u,start,1.191),(u,end,1.191),.073,"walnut",16)
            if eva:
                for v in (8.28,11.72):
                    m.b(u,v,.192,.249,.223,.365,"saffron")
                    m.b(u,v,.43,.163,.183,.131,"lamp")
                for j in range(7):
                    m.b(u+.374,8.714+j*.428,.054,.671,.146,.018,"saffron")
            posts=[y0+.5,(y0+y1)/2,y1-.5]
            if x==177.:
                posts=[y0+.5,8.28,11.72,y1-.5] if eva else [y0+.5,12.,y1-.5]
            for y in posts:
                m.b(u,y,2.39,.254,.377,4.78,"sea",True,.045)
                m.b(u,y,1.39,.286,.414,.133,"saffron")
                m.beam((u,y,3.78),(u-s*.716,y,4.732),.337,.354,"chalk")
            m.b(u,(y0+y1)*.5,4.793,.29,y1-y0,.234,"bronze")
            m.b(u-s*.242,(y0+y1)*.5,.069,.091,y1-y0,.033,"lamp")
        m.b(x,(y0+y1)*.5,.022,2*w-.15,y1-y0,.039,"service")
    plaque(m,114.948,-28.63,3.154,"总装船坞",3.43,"saffron",-1,"x",.91)
    plaque(m,179.61,4.248,3.926,"总装船坞",3.177,"saffron",-1,"x",.786)
    for x,y,z in ((114.948,-28.63,3.51),(179.61,4.248,4.188)):
        for s in (-1,1):m.strip((x,y+s*1.29,z),(x,y+s*1.29,4.841),.039,"bronze")
    for j in range(12):
        x=116.6+5.059*j
        for s in (-1,1):
            m.b(x,1.851*s,2.21,.211,.191,4.402,"chalk",False,.036)
            m.b(x,1.838*s,1.121,.234,.235,.148,"bronze")
            m.beam((x,1.825*s,3.61),(x,1.281*s,4.293),.202,.173,"sea")
        m.b(x,0,4.312,.272,3.7,.135,"bronze")
        m.b(x,0,4.199,.096,1.853,.11,"lamp")
    return m


def axial():
    m=Model(500)
    # A vault of segmented bearing rings cut away at promenade level. No beams
    # across the live atlas, directory approach or either mezzanine stair.
    m.b(31.42,6.011,.002,37.249,23.002,.011,"paving")
    def p(x,a,r):
        return (x,6.09+r*cos(a),4.07+r*sin(a))
    for j in range(5):
        x=15.36+j*8.074
        start,end=-.387,pi+.387
        for lo,hi,w,kind in ((10.69,11.013,.676,"hull"),(9.81,10.728,.719,"chalk"),
                            (9.766,9.852,.506,"brass"),(9.651,9.759,.142,"hull")):
            m.rings([[p(x+dx,a,r) for r,dx in ((lo,-w),(hi,-w),(hi,w),(lo,w))]
                     for a in [start+(end-start)*k/92 for k in range(93)]],kind,True)
        for k in range(18):
            a=start+(end-start)*(k+.5)/18
            for dx,r,t,kind in ((-.745,10.244,.229,"plaster"),(-.773,10.24,.124,"hull"),(.747,10.252,.173,"bronze")):
                m.rings([[p(x+dx+dq,b,r+dr) for dq,dr in ((-.025,-t),(-.025,t),(.025,t),(.025,-t))]
                         for b in [a+q*.017 for q in range(-4,5)]],kind,True)
            if k%3==0:
                for b in (a-.037,a+.037):
                    m.strip(p(x-.86,b,9.81),p(x-.86,b,10.712),.059,"saffron")
        for s in (-1,1):
            m.hit(x,6.09+10.12*s,2.05,1.39,1.331,4.1)
            for h in (1.16,3.68):
                m.b(x,6.09+9.9*s,h,1.48,.875,.119,"brass")
    for a in (.63,.91,1.42,1.72,2.232,2.51):
        m.strip(p(12.81,a,10.81),p(54.61,a,10.81),.261,"sea")
        m.strip(p(12.81,a,10.531),p(54.61,a,10.531),.084,"milk")
    for y in (-6.414,18.72):
        for h in (5.844,10.662):
            for k in range(11):
                x=15.133+3.64*k
                m.b(x,y,h+1.71,3.343,.216,3.331,"navy",False,.127)
                m.b(x,y+(.146 if y<0 else -.146),h+1.62,2.88,.091,1.92,"sea",False,.083)
                for i in (-1,0,1):
                    m.b(x+.898*i,y+(.214 if y<0 else -.214),h+1.737,.774,.059,1.25,
                        "lamp" if (k+i)%3 else "indigo",False,.028)
    # Keep the rear stair route free. This wheel is a real relief, above and beyond it.
    for r,w,kind in ((6.739,.211,"sea"),(6.37,.172,"glint"),(5.92,.264,"plaster"),(5.326,.054,"lamp"),(1.416,.271,"brass")):
        m.hoop(54.888,6.09,7.672,r,w,kind,pi/2,160)
    m.strip((55.34,6.09,7.672),(54.53,6.09,7.672),1.192,"sea",52)
    for k in range(48):
        a=k*tau/48
        def at(r):
            return (54.88,6.09+r*cos(a),7.672+r*sin(a))
        m.strip(at(5.526),at(6.313),.067,"brass" if k%4 else "milk")
        if k%16==0:m.beam(at(1.43),at(5.83),.521,.788,"chalk")
    for y in (1.544,10.56):
        for j in range(2):
            x0=15.62 if j==0 else 38.664
            x1=24.9 if j==0 else 47.436
            if y<2 and j==0:continue
            for h in (.442,1.09):m.strip((x0,y,h),(x1,y,h),.042 if h<1 else .065,"brass")
            for t in range(9):m.b(x0+(x1-x0)*t/8,y,.541,.082,.082,1.112,"bronze")
            m.hit((x0+x1)*.5,y,.562,x1-x0,.143,1.113)
    for y in (-1.324,1.324):
        m.b(22.129,y,.055,17.92,.203,.014,"brass")
    plaque(m,23.31,2.693,4.853,"主轴大厅",5.79,"saffron",-1,"x",1.365)
    return m


def collar():
    """Curved pressure jambs at Dock 01. Local coordinates are relative to (410,44.2,90.025)."""
    m=Model(231)
    for j in range(8):
        y=110.8-12.5*j-1.67
        for lo,hi,d,mat in ((2.82,3.41,.424,"hull"),(2.559,3.106,.419,"chalk"),
                            (2.441,2.608,.371,"bronze"),(2.35,2.452,.285,"ink")):
            def path(r):
                R=r-1.247
                return [(-r,-.018)]+[(side*(1.247+R*sin(a)),2.314+R*cos(a))
                    for side in (-1,1) for i in (range(12,-1,-1) if side<0 else range(13))
                    for a in (i*pi/24,)]+[(r,-.018)]
            m.rings([[(x,y-d,z),(x,y+d,z),(u,y+d,v),(u,y-d,v)]
                     for (x,z),(u,v) in zip(path(lo),path(hi))],mat,True)
        for s in (-1,1):
            m.b(s*2.89,y,1.25,1.071,.812,2.51,"sea",True,.069)
            for h in (.49,2.07,2.271):m.b(s*2.889,y,h,1.11,.868,.119,"saffron")
            m.b(s*2.59,y+.465,1.51,.364,.152,.911,"bronze",False,.055)
            m.b(s*2.588,y+.554,1.521,.092,.044,.673,"lamp")
            for h in (.32,2.831):
                m.strip((s*2.734,y+.338,h),(s*2.734,y+.529,h),.132,"bronze",12)
        if j in (1,7):
            plaque(m,0,y,3.311,"DOCK  01",3.029,"saffron",1,"y",.661)
            m.b(0,y,3.863,4.185,.642,.639,"hull",False,.034)
    for s in (-1,1):
        m.strip((s*2.317,11.68,1.157),(s*2.317,109.87,1.157),.065,"walnut",16)
        m.strip((s*2.317,11.68,.792),(s*2.317,109.87,.792),.035,"brass")
        m.hit(s*2.317,60.78,.58,.116,98.12,1.16)
        for j in range(38):
            y=12.26+j*2.591
            m.b(2.32*s,y,.573,.092,.12,1.158,"bronze",False,.022)
            m.b(2.172*s,y,.098,.094,1.04,.139,"lamp",False,.034)
            m.b(s*1.381,y,.022,.147,.236,.019,"brass")
        for k in range(9):
            y=12.07+k*12.139
            m.b(s*2.193,y,.054,.27,12.06,.068,"sea")
    return m


def tender():
    # A moored civil shuttle behind the first three pressure windows, outside the walkable envelope.
    m=Model(310)
    cx=-6.972
    def p(a,q,w=0):
        r=2.209*sqrt(max(.001,1.-max(0.,(q-88)/7.61,(73.-q)/4.31)**2))+w
        return cx+r*cos(a),q,2.73+.893*r*sin(a)
    stations=[68.74,69.1,70.,71.,73.,76.,79.,82.,85.,88.,90.,92.,93.5,94.61,95.23,95.51,95.599]
    for j,(a,b) in enumerate(zip(stations,stations[1:])):
        for k in range(24):
            kind="plaster" if (j+k)%9==0 else "ceramic"
            if k in (0,11,12,23) or j==5:kind="saffron"
            if k in (1,2,3) and 10<=j<=13:kind="window"
            if k in (1,2) and 4<=j<=8:kind="navy"
            m.patch(3,4,lambda u,v:p((k+.015+.97*u)*pi/12,a+.007+v*(b-a-.014)),kind,.572,b-a)
    for q in (72.,78.,86.,89.):
        m.tube([p(k*tau/56,q,.029) for k in range(57)],.035,"bronze")
        for h in (.513,1.096):
            m.b(cx,q,h,2.87,.389,.417,"hull",False,.052)
    for s in (-1,1):
        m.b(cx+s*1.25,78.,.196,.497,16.019,.381,"bronze",False,.072)
        for h in (2.52,3.39):
            m.strip((cx+s*.85,94.28,h),(cx+s*.85,95.43,h),.119,"lamp",24)
    # Cockpit surround, luminous portholes and external docking receiver.
    for j in range(6):
        q=74.8+2.203*j
        for x,r,paint in ((2.119,.413,"bronze"),(2.156,.356,"hull"),(2.193,.285,"ice" if j%3 else "navy")):
            m.strip((cx+1.791,q,3.506),(cx+x,q,3.506),r,paint,24)
    for q in (74.,86.):
        m.b(cx+2.55,q,1.491,.419,1.046,2.26,"hull",False,.18)
        m.b(cx+2.56,q,.563,.869,1.637,.377,"saffron")
    return m

if __name__=="__main__":
    publish(Botanical.planting())
    publish(dict(TeaHouse=lambda: UpperGardens.tea_room(plaque),SkyPods=lambda: UpperGardens.glasshouses(arc,plaque)))
    publish(dict(FruitLoft=fruit_lanterns,Fanlight=fanlight))
    publish(dict(Colonnade=Promenades.colonnade,Arbor=Promenades.arbor,Bazaar=Promenades.bazaar))
    publish(dict(Arcade=vault,Meridian=observatory,FruitCourt=orchard))
    publish(dict(TidalCourt=tidal_pool,StillCourt=stillwater,TidalSheet=lambda:pool_water(True),
                 StillSheet=lambda:pool_water(False),Spill=spill))
    publish(dict(TidalBase=lambda:basin(True),StillBase=lambda:basin(False),
                 PlatformWing=platform,Orangery=conservatory,Kilns=ceramic_market))
    publish(dict(Crossline=coachwork,LightCourt=lanterns))
    publish(dict(Liner=liner,KeelWalk=yard_walk,KeelDock=Berth.berth,HullFit=Berth.fittings))
    publish(dict(Rotunda=axial,Collar=collar,Tender=tender))
