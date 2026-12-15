"""Pressurised rooms and independently driven parts of Meridian's B deck.

Coordinates in metres, Z up, +X toward the operator at each machine.
Blocks.py exports the static shell and the moving parts separately.
"""
import math
from math import cos, sin, pi

tau=2*pi


def race(m,x,a,b,z,heavy=False):
    """A suspended trunk, saddles, parallel supply/return and bundled cables."""
    box=m.b
    n=max(1,round((b-a)/4.6))
    r=.135 if heavy else .085
    for i,t in enumerate((-.38,-.08,.23,.39)):
        radius=[r*.91,r,r*.49,r*.49][i]
        m.rod((x+t,a,z),(x+t,b,z),radius,("hull","copper","ink","sea")[i],8)
    for i in range(n+1):
        y=a+.1+(b-a-.2)*i/n
        box(x,y,z-.16,1.17,.115,.084,"hull")
        for s in (-1,1):
            box(x+s*.54,y,z+.144,.056,.09,.68,"bronze")
        if i%2==0:
            for t in (-.38,-.08):
                m.rod((x+t,y-.12,z),(x+t,y+.12,z),r+.028,"brass" if t<-.1 else "fog")
    box(x+.31,(a+b)/2,z-.099,.39,b-a,.05,"basalt")


def wall(m,x0,y0,x1,y1,h,skin,trim,port=None,gap=2.84,lit=True,windows=True):
    """Panelled room divider. The opening is empty, with a separate lintel collision."""
    length=abs(x1-x0)+abs(y1-y0)
    vertical=abs(x1-x0)<.01
    assert length>0 and x1>=x0 and y1>=y0
    def box(u,z,w,t,d,mat,solid=False,offset=0):
        if vertical:m.b(x0+offset,y0+u,z,d,w,t,mat,solid)
        else:m.b(x0+u,y0+offset,z,w,d,t,mat,solid)
    spans=[(0,length)]
    if port is not None:
        left,right=port-.5*gap,port+.5*gap
        assert left>.1 and right<length-.1,(length,port,gap)
        spans=[(0,left),(right,length)]
        door=min(3.08,h-.39)
        box(port,(h+door)/2,gap,h-door,.33,skin,True)
        box(port,door+.1,gap+.38,.24,.53,"basalt")
        box(port,door-.045,gap-.19,.065,.31,"milk" if lit else trim)
        for u in (left,right):
            box(u,door/2,.224,door+.16,.45,"hull")
            box(u,1.61,.135,2.49,.47,trim)
            box(u,2.34,.069,.44,.48,"aqua" if lit else "brass")
    for j,(a,b) in enumerate(spans):
        u,w=(a+b)/2,b-a
        glazed=windows and w>3.6 and (j==1 or w>6.2)
        if glazed:
            # Recessed, open viewing slot over a deep sill.
            box(u,.51,w,1.42,.24,skin,True)
            box(u,(h+2.43)/2,w,h-2.43,.24,skin,True)
            box(u,1.18,w,.13,.40,trim)
            box(u,2.45,w,.135,.35,"hull")
            for f in (0.,.24,.76,1.):
                box(a+.11+f*(w-.22),1.82,.17,1.31,.28,"hull")
            for t in (-1.,1.):
                box(u+t*w*.38,1.81,w*.22,1.18,.116,"window")
        else:
            box(u,h*.5-.11,w,h+.22,.24,skin,True)
            if w>2.45:
                box(u,1.73,w-.39,1.44,.251,"fog" if skin=="chalk" else "window")
                box(u,1.04,w-.24,.09,.34,trim)
        box(u,.33,w,.35,.293,"basalt")
        box(u,h-.18,w,.31,.38,trim)
        n=max(1,round(w/3.2))
        for k in range(n+1):
            t=a+.055+(w-.11)*k/n
            box(t,h*.5,.092,h,.29,"hull" if skin!="hull" else "basalt")


def rooms(m,name,v,h):
    """Keep the spine and both cross-streets continuous between enclosed wings."""
    accent={"Homes":"cedar","Kitchen":"clay","Archive":"oak","Gym":"saffron","Ward":"sea",
            "Assay":"copper","Water":"sea","Workshop":"saffron","Depot":"clay",
            "Farm":"kelp","Observatory":"indigo","Grove":"jade"}[name]
    industrial=name in ("Workshop","Water","Depot")
    skin="hull" if industrial else "chalk" if name in ("Ward","Assay","Homes") else "fog"
    for s in (-1,1):
        z=h-(1.65 if name not in ("Grove","Gym","Farm") else 1.11)
        x=3.25*s
        race(m,x,-22.2,22.2,z,industrial)
        for y in (-21.98,-10.81,0,10.81,21.98):
            m.b(x,y,z+.56,1.46,.17,.23,"basalt")
            m.b(x,y,z+.99,.12,.16,.8,"hull")
        if name=="Grove":continue
        # Open park and greenhouses retain their canopy. Other uses have
        # full-depth rooms, entered from the ends or the central gallery.
        loft=name in ("Farm","Gym")
        ceiling=min(h-1.43,4.66 if not industrial else 6.63)
        if loft:ceiling=3.74
        if name in ("Archive","Homes"):ceiling=5.97
        if name=="Water":ceiling=7.58
        if name=="Observatory":
            wall(m,-15.1,12.5*s,15.1,12.5*s,4.7,skin,accent,15.1,4.2)
            wall(m,-15.1,22.25*s,15.1,22.25*s,4.7,skin,accent,15.1,4.2)
            for a in (-15.1,15.1):
                wall(m,a,12.5 if s>0 else -22.25,a,22.25 if s>0 else -12.5,4.7,skin,accent)
            m.b(0,17.36*s,4.82,30.42,9.97,.24,"hull")
            m.b(0,17.36*s,4.67,20,.29,.079,"milk")
            continue
        for i,(lo,hi) in enumerate(((-22.28,-12.51),(-9.08,9.08),(12.51,22.28))):
            if loft and i!=1:continue
            x0,x1=(2.12,14.66) if s>0 else (-14.66,-2.12)
            cx=(x0+x1)/2
            mid=(lo+hi)/2
            t=ceiling-(.34 if i!=1 and v and name!="Water" else 0)
            for y in (lo,hi):
                # Stagger entrances on the transverse streets.
                outward=abs(y)>21.9
                if outward and loft:continue
                u=3.02 if s>0 else 9.52
                if v and i==1 and y<0 and not industrial:u=12.54-u
                wall(m,x0,y,x1,y,t,skin,accent,None if outward else u,2.67,windows=not industrial or not outward)
            port=(hi-lo)/2
            if i==1 and name in ("Workshop","Assay","Kitchen","Gym","Ward"):port+=(-4.41 if v else 4.41)
            wall(m,2.12*s,lo,2.12*s,hi,t,skin,accent,port,3.32 if i==1 else 2.62)
            if not loft:
                wall(m,14.66*s,lo,14.66*s,hi,t,skin,accent,windows=name not in ("Depot","Homes"))
                m.b(cx,mid,t+.075,12.78,hi-lo+.19,.166,"hull" if industrial else "fog")
                for a in (-1,1):
                    m.b(cx+3.49*a,mid,t-.103,.36,hi-lo-.51,.192,"basalt")
                    m.b(cx+3.49*a,mid,t-.221,.202,hi-lo-.77,.057,"milk")
                if industrial or name=="Assay":
                    race(m,12.99*s,lo+.17,hi-.17,t-.54,True)
                    for y in (lo+.3,hi-.3):
                        m.beam((s*14.34,y,t-1.52),(s*11.87,y,t-.12),.23,.31,accent)
            if name in ("Workshop","Assay"):
                for d in (-1,1):
                    y=mid+d*(hi-lo)*.33
                    m.b(s*13.75,y,1.52,1.36,2.25,3.34,skin,True,.07)
                    for j in range(5):
                        m.b(s*13.04,y,.42+j*.52,.086,2.09,.47,"fog" if j%3 else accent)
                        m.b(s*12.97,y-.62,.5+j*.52,.064,.59,.081,"ink")


def process_rooms(m,name,v,h):
    # SM_Drive*Base and its movable axes are installed at runtime at these six pads.
    press=name=="Workshop"
    for s in (-1,1):
        for y in (-17.32,0,17.32):
            x=s*8.6
            z=.093+.00028*y*y
            m.curved(x,y,z-.08,5.61,5.74,.18,.82,"basalt" if press else "fog")
            for a in (-1,1):
                m.b(x,y+2.64*a,z+.033,4.57,.116,.042,"saffron" if press else "sea")
                for t in range(8):
                    m.b(x-1.78+t*.51,y+a*2.491,z+.031,.118,.23,.04,"hull",turn=.55)
            for i in (0,1,2):
                a=x+2.11*s
                b=y+.17*(i-1)
                m.rod((a,b,.31),(a,b,3.66),.068,("copper","ink","hull")[i])
                m.rod((a,b,3.66),(s*13.91,b,3.66),.068,("copper","ink","hull")[i])
            m.b(x+s*2.11,y,1.96,.39,.73,.41,"hull")
            if press:
                for d in (-1,1):
                    m.b(x+d*2.62,y,5.37,.33,8.83,.58,"saffron")
                    for j in (-1,1):
                        m.b(x+d*2.62,y+j*4.,5.81,.17,.32,1.61,"hull")
                m.b(x,y+1.71,5.01,5.73,.53,.35,"clay")
                for i in (-1,1):
                    m.rod((x+i*.76,y+1.71,4.91),(x+i*.76,y+1.71,3.91),.037,"ink")
                m.b(x,y+1.71,3.94,2.51,.34,.26,"saffron")
            else:
                m.curved(x,y,4.02,4.71,4.83,.33,.61,"chalk")
                m.hoop(x,y,3.81,1.81,.091,"milk",segments=32)
                for i in (-1,1):m.b(x+i*1.74,y,4.37,.13,2.48,.74,"hull")
            if y==0:
                for j in (-1,1):
                    m.counter(s*9,j*6.91,3.07,"hull" if press else "sea")
                    if press:m.case(s*9,j*6.91,1.06,.91,1.96,.49,"clay")
                    else:
                        for k in range(8):
                            m.cylinder(s*9,j*6.91-1.1+.31*k,[(1.05,.092),(1.35,.103),(1.42,.062)],"jade" if k%2 else "ice",8)


def gauge(m,x,y,a,h):
    # Strap the risers to the vessel. The lower elbows mark the return header.
    for s in (-1,1):
        p=x-a*1.87
        t=y+s*1.54
        top=h-.93
        for z in (1.04,top):
            m.rod((x-a*1.34,t,z),(p,t,z),.109,"hull",12)
            m.rod((p,t,z),(p,t,z+.154),.156,"brass",12)
        m.rod((p,t,1.04),(p,t,top),.103,"copper" if s>0 else "ice",12)
        for z in (1.85,top-.68):
            m.b(p+.065*a,t,z,.43,.26,.161,"hull")
        m.b(x-2.13*a,y+s*.72,1.71,.176,.13,1.24,"fog")
    m.rod((x-2.24*a,y,2.58),(x-2.24*a,y,h-.83),.093,"hull",12)
    m.rod((x-2.24*a,y,h-.83),(x-1.68*a,y,h-.83),.093,"hull",12)
    m.hoop(x-2.26*a,y,3.32,.373,.071,"brass",pi/2,32)
    m.rod((x-2.16*a,y,3.32),(x-2.259*a,y,3.32),.349,"ink",32)
    for i in range(15):
        u=pi*(i-2)/10
        m.rod((x-2.277*a,y+.231*cos(u),3.32+.231*sin(u)),
              (x-2.277*a,y+.289*cos(u),3.32+.289*sin(u)),.013,"clay" if i<3 else "ice",6)
    m.rod((x-2.31*a,y,3.32),(x-2.31*a,y-.16,3.51),.024,"glow")

    # Grounded control housing on the inward side of each tank.
    m.b(x-2.24*a,y,1.61,.57,1.32,1.89,"basalt",True,.069)
    m.b(x-2.54*a,y,2.11,.06,1.08,.43,"screen")
    m.rod((x-2.43*a,y,1.43),(x-2.76*a,y,1.43),.09,"brass",12)
    for j in range(6):m.b(x-2.58*a,y-.44+j*.17,2.04,.033,.074,.10+.029*j,"aqua")


def machines(Block):
    """A rotary seal former and a three-position optical mineral analyser."""
    for press in (True,False):
        m=Block("machine")
        b=m.b
        hue="saffron" if press else "sea"
        case="hull" if press else "chalk"
        m.curved(-.24,0,.14,3.85,3.33,.44,.36,"basalt",True)
        m.curved(-.24,0,.51,3.74,3.19,.57,.38,case,True)
        m.curved(-.24,0,.80,3.79,3.27,.12,.36,"ink")
        b(-1.64,0,1.71,.74,2.23,2.83,case,True,.12)
        b(-1.24,0,1.76,.11,1.95,1.83,"grid")
        for j in range(11):
            b(-1.17,0,.99+j*.149,.05,1.77,.047,"hull")
        for s in (-1,1):
            y=s*1.34
            b(-1.64,y,1.82,.59,.38,3.28,hue,True,.079)
            m.beam((-1.67,y,2.12),(-.42,y,3.28),.17,.22,"hull")
            b(-.53,y,3.33,2.94,.34,.28,case,False,.055)
            b(-.49,y,3.17,2.64,.12,.064,"milk")
            b(.0,y,1.08,3.61,.11,.42,hue,False,.035)
            m.rod((1.37,y,.27),(1.37,y,1.37),.081,"brass")
            for j in range(13):
                b(-1.22+j*.21,s*1.591,.56,.084,.08,.23,"ink")
            for i in range(3):
                m.rod((-1.63,s*(1.09+.081*i),3.2),(-1.63,s*(1.09+.081*i),3.73),.043,"copper" if i==0 else "ink")
        m.curved(-.48,0,3.47,3.12,3.22,.33,.35,case)
        m.curved(-.48,0,3.68,2.74,2.81,.136,.27,hue)
        b(1.67,-.89,.88,.49,.84,1.33,"basalt",True,.053)
        b(1.71,-.89,1.53,.37,1.32,.77,case,True,.06)
        b(1.862,-.89,1.976,.111,.19,.192,"hull")
        b(1.865,-.89,2.05,.092,1.15,.171,"ink")
        b(1.909,-.89,1.55,.038,1.187,.61,"ink")
        for j in range(5):
            b(1.934,-1.36+.088*j,1.53,.021,.053,.19+.15*sin(j*.94),"aqua" if not press else "glow")
        b(1.935,-.623,1.56,.025,.52,.38,"screen")
        b(1.93,-.89,1.118,.47,1.31,.092,"hull",True,.027)
        for i in range(6):
            m.cylinder(1.977,-1.34+.18*i,[(1.165,.065),(1.20,.068)],"clay" if i==0 else "ice" if i%2 else "jade",12)
        for j in range(4):
            b(1.626,.54,.41+.098*j,.018,1.12,.052,"grid")
        m.cylinder(0,0,[(.85,1.23),(.931,1.23),(.982,1.113)],"bronze",48)
        if press:
            # A swing arm on a vertical kingpin feeds the telescoping deposition head.
            m.cylinder(-1.01,0,[(.97,.25),(2.8,.232),(3.28,.36)],"basalt",22)
            for h in (1.44,1.91,2.77,3.14):m.hoop(-1.01,0,h,.25,.052,"brass")
        else:
            m.cylinder(.61,0,[(2.76,.19),(2.98,.23),(3.4,.21)],"hull",24)
            m.hoop(.61,0,3.13,.414,.057,"aqua")
        m.publish("SM_Drive"+("Forge" if press else "Scope")+"Base")
        m=Block("platen")
        m.cylinder(0,0,[(0,1.106),(.103,1.104),(.14,1.044)],"basalt" if press else "ceramic",48)
        for j in range(36):
            t=j*tau/36
            m.b(1.105*cos(t),1.105*sin(t),.054,.026,.083,.084,"brass" if j%3 else "ice",turn=t)
        if press:
            for j in range(6):
                t=j*tau/6
                m.b(.889*cos(t),.889*sin(t),.202,.256,.22,.15,"hull",False,.021,t)
                m.b(.86*cos(t),.86*sin(t),.277,.10,.17,.025,"saffron",turn=t)
        else:
            for j in range(3):
                x,y=.61*cos(j*tau/3),.61*sin(j*tau/3)
                m.cylinder(x,y,[(.14,.37),(.22,.34),(.266,.31)],"bronze",24)
                m.hoop(x,y,.235,.34,.026,"aqua")
                m.cylinder(x,y,[(.266,.233),(.39,.27),(.58,.177),(.619,.094)],("basalt","copper","ice")[j],7+j)
        m.publish("SM_Drive"+("Chuck" if press else "Slide"))

    m=Block("swivel")
    m.cylinder(0,0,[(-.24,.343),(.18,.347),(.27,.289)],"hull",24)
    m.b(.799,0,0,1.73,.562,.41,"saffron",False,.079)
    for s in (-1,1):
        m.rod((.0,s*.26,.182),(1.59,s*.26,.182),.047,"copper")
        m.b(.86,s*.283,0,.85,.035,.147,"ink")
    m.cylinder(1.61,0,[(-.38,.22),(-.25,.36),(.19,.373),(.31,.24)],"hull",24)
    m.hoop(1.61,0,-.29,.31,.041,"glow")
    m.publish("SM_DriveArm")
    for press in (True,False):
        m=Block("head")
        if press:
            m.cylinder(0,0,[(0,.055),(.16,.13),(.18,.181),(.56,.194),(.58,.117),(1.37,.117)],"fog",22)
            m.hoop(0,0,.234,.178,.049,"copper")
        else:
            m.cylinder(0,0,[(0,.283),(.13,.323),(.22,.245),(.41,.328),(.65,.322),(.76,.146),(1.43,.141)],"sea",32)
            m.hoop(0,0,.062,.319,.032,"ice")
        for j in range(5):
            m.hoop(0,0,.31+.045*j,.184 if press else .261,.024,"basalt",segments=24)
        m.publish("SM_Drive"+("Nozzle" if press else "Optics"))
    m=Block("seal")
    for i in range(7):
        m.hoop(0,0,.046+i*.066,.603,.083,"copper" if i in (1,5) else "fog",segments=48)
    m.publish("SM_DriveSeal")
    m=Block("handwheel")
    m.hoop(0,0,0,.357,.055,"clay",pi/2)
    for j in range(3):
        t=tau*j/3
        m.rod((0,0,0),(0,.36*cos(t),.36*sin(t)),.042,"brass")
    m.rod((0,.36,0),(.136,.36,0),.056,"hull",12)
    m.rod((-.08,0,0),(.054,0,0),.091,"fog",14)
    m.publish("SM_DriveValve")
    m=Block("drum")
    m.rod((-2.11,0,0),(2.11,0,0),.149,"fog",14)
    for j in range(4):
        t=tau*j/4
        m.rod((-2.09,.142*cos(t),.142*sin(t)),(2.09,.142*cos(t),.142*sin(t)),.014,"basalt",6)
    for s in (-1,1):
        m.rod((1.81*s,0,0),(1.94*s,0,0),.154,"ink",16)
        m.b(1.865*s,0,.15,.129,.093,.021,"saffron")
    m.publish("SM_DriveRoller")
    m=Block("baggage")
    for i in (-1,1):
        x=i*.94
        m.case(x,0,0,1.52,1.74,1.16 if i==1 else .84,"sea" if i==1 else "clay")
        for d in (-1,1):
            m.b(x+d*.49,0,.593 if i==1 else .44,.086,1.79,1.186 if i==1 else .884,"ink")
        m.b(x+.798,0,.38,.041,.64,.29,"chalk")
        for j in range(14):
            m.b(x+.824,-.26+j*.039,.38,.017,.013 if j%3 else .027,.196,"ink")
    m.colliders.append(((0,0,.55),(3.41,1.76,1.1)))
    m.publish("SM_DriveCases")
    for name,col in (("Ready","aqua"),("Run","glow"),("Hold","milk")):
        m=Block("beacon")
        m.cylinder(0,0,[(0,.121),(.052,.144),(.34,.138),(.385,.108)],col,16)
        for h in (.046,.325):m.hoop(0,0,h,.142,.019,"hull",segments=16)
        m.publish("SM_Drive"+name)


def baggage(m,y,side):
    b=m.b
    for x in (51.,55.47):
        b(x,y,.93,.15,9.,.45,"saffron")
        for k in range(12):
            b(x,y-4.02+k*.73,1.169,.116,.33,.022,"ink")
    # Inspection arch and photo gate between the two controls.
    for x in (50.89,55.58):
        b(x,y,1.56,.32,.79,3.24,"basalt",True,.062)
        b(x,y,1.87,.36,.21,2.11,"sea")
    b(53.21,y,3.08,5.03,1.02,.52,"clay",False,.09)
    b(53.21,y,2.79,4.38,.31,.075,"ice")
    for s in (-1,1):
        t=y+s*3.33
        b(55.54,t,.83,.59,.94,1.86,"basalt",True,.064)
        b(55.87,t,1.54,.081,.79,.41,"screen")
        b(55.88,t,1.22,.43,.94,.084,"hull")
        for i in range(3):
            m.cylinder(55.96,t-.24+i*.24,[(1.26,.072),(1.31,.076)],"jade" if i else "saffron",12)
        b(55.54,t,1.81,.37,.42,.105,"hull")
        b(55.78,t,2.07,.111,.13,.63,"hull")
        b(55.85,t,2.41,.09,1.06,.225,"ink")
    for x in (51.23,55.16):
        b(x,y-side*4.49,1.14,.37,.11,.46,"ink")
        b(x,y+side*4.49,1.14,.37,.11,.46,"ink")


def lobby(m,garden):
    for s in (-1,1):
        lo,hi=(3.65,16.39) if s>0 else (-16.39,-3.65)
        trim="cedar" if garden else "clay"
        skin="sea" if garden else "hull"
        race(m,58.31,lo,hi,6.44,not garden)
        for y in (s*3.67,s*16.4):
            wall(m,46.86,y,76.42,y,5.46,skin,trim,11.38 if not garden else 12.1,3.67)
            if s*y<4:
                # Seats open toward a second entrance, with clear paths on both sides.
                wall(m,76.42,lo,76.42,hi,5.46,skin,trim,(hi-lo)*.5,4.61)
            for j in range(5):
                a=47.1+j*5.93
                m.beam((a,y,5.48),(a+2.95,y,6.94),.23,.25,trim)
                m.beam((a+2.95,y,6.94),(a+5.89,y,5.48),.23,.25,"hull")
        wall(m,46.86,lo,46.86,hi,5.46,skin,trim,(hi-lo)*.5,3.53)
        if not garden:
            # The check-in desks share an office with a doorway to baggage claim.
            wall(m,63.48,lo,63.48,hi,5.35,"hull","saffron",6.51,3.9)


def loggia(m,skin,h):
    # Only build above the existing bedrooms and window furniture here.
    race(m,-7.97,-22.82,22.82,h-1.17)
    for y in (-21.4,0,21.4):
        m.b(0,y,h-.69,21.6,.27,.25,"hull")
        for s in (-1,1):
            m.beam((s*6.21,y,h-.77),(s*10.03,y,h-3.27),.29,.36,skin)
            m.b(s*10.03,y,h-1.6,.22,.24,3.21,"basalt")


def kiln(m):
    # Three walk-in volumes, connected by a recessed public gallery.
    # Leave the Crossline approach clear, and the four existing counter datums intact.
    b=m.b
    for n,(lo,hi,h,skin,trim) in enumerate(((-37.94,-16.12,6.23,"hull","saffron"),
            (-15.73,7.29,5.03,"fog","sea"),(7.61,29.48,5.57,"cedar","clay"))):
        y=(lo+hi)/2
        length=hi-lo
        left=(80.51,78.97,80.24)[n]
        edge=(91.47,91.05,91.73)[n]
        for t in (lo,hi):
            wall(m,left,t,edge,t,h,skin,trim,3.14,3.09)
        wall(m,left,lo,left,hi,h,skin,trim,hi-y,3.1)
        for i,(a,c,door) in enumerate(((lo,y,(-33,-10,13)[n]),(y,hi,(-21.5,1.5,23.16)[n]))):
            wall(m,edge,a,edge,c,h,skin,trim,door-a,4.38 if n!=2 else 5.14)
            b(edge+.18,door,3.67,.26,5.07,.61,"basalt")
            for j in range(i+2*n+1):
                b(edge+.328,door-2.18+.18*j,3.67,.07,.096,.43,"glow" if n!=1 else "aqua")
            b(edge+.73,door,4.28,1.84,5.76,.18,trim,False,.033)
            for k in (-1,1):
                m.rod((edge+.09,door+2.52*k,4.98),(edge+1.47,door+2.52*k,4.27),.059,"brass")
        m.curved((edge+left)/2,y,h+.11,edge-left+.64,length+.24,.33,.29,skin)
        for x in (left+1.46,edge-1.93):
            race(m,x,lo+.19,hi-.19,h-.68,True)
            for t in (-1,1):
                b(x+.82,y+t*length*.237,h-.23,.27,length*.405,.42,"basalt")
                b(x+.82,y+t*length*.237,h-.49,.21,length*.391,.078,"milk")
        for k in range(6):
            t=lo+.44+k*(length-.86)/5
            b((edge+left)/2,t,h-.21,edge-left,.23,.33,"hull")
            m.beam((left+.16,t,h-1.72),(left+2.31,t,h-.28),.21,.31,trim)
        if n==0:
            for t in (-33.,-21.5):
                b(87.15,t,1.04,2.06,5.02,2.25,"hull",True,.081)
                for j in range(4):
                    b(87.14,t,.37+.84*j,2.29,5.48,.121,"saffron")
                    for k in range(3):
                        m.case(87.28,t+(k-1)*1.73,.433+.84*j,1.84,1.49,.674,
                               m.r.choice(("fog","hull","sea","clay")))
            for i in range(9):
                b(81.42,lo+1.7+i*2.25,1.8,1.18,2.07,3.9,"hull",True,.052)
                for j in range(4):
                    b(82.05,lo+1.7+i*2.25,.63+j*.84,.081,1.86,.72,"fog" if (i+j)%4 else "clay")
        elif n==1:
            wall(m,left,y,edge,y,4.92,"fog","sea",4.13)
            for i,t in enumerate((-10.,1.5)):
                m.counter(87.62,t,5.43,"hull","fog")
                for j in range(3):
                    b(79.65,t,.96+.91*j,1.22,7.71,.16,"hull")
                    for k in range(7):
                        if i:
                            m.hoop(80.02,t-3+k,1.41+j*.91,.331,.064,"copper",pi/2,20)
                        else:
                            m.cylinder(79.77,t-3+k,[(1.06+.91*j,.29),(1.47+.91*j,.32),(1.58+.91*j,.13)],("hull","bronze","clay")[k%3],7)
                m.colliders.append(((79.71,t,1.79),(1.27,7.75,3.71)))
                b(85.89,t,2.18,.34,6.78,4.62,"fog",True,.058)
                b(86.076,t,2.01,.13,5.89,1.77,"grid")
                for j in (-1,1):
                    m.console(87.37,t+1.91*j,1.05,.858)
                    m.rod((86.14,t+1.99*j,2.85),(88.26,t+1.99*j,2.85),.069,"bronze")
                b(88.22,t,2.84,.22,4.26,.14,"milk")
        else:
            for x,t in ((82.72,12.8),(82.72,20.8),(86.72,26.39)):
                m.cylinder(x,t,[(-.09,.44),(.91,.24),(.949,1.29),(1.05,1.31)],"oak",24)
                m.colliders.append(((x,t,.57),(2.34,2.34,1.14)))
                for j in range(4):m.stool(x+1.88*cos(j*pi/2),t+1.88*sin(j*pi/2),"sea",.62)
                m.plant(x,t,1.05,.47,13)
                m.rod((x,t,2.94),(x,t,h),.039,"ink")
                m.cylinder(x,t,[(2.59,.61),(2.71,.61),(3.18,.21)],"copper",24)
                m.cylinder(x,t,[(2.563,.51),(2.6,.51)],"milk",24)
            for t in (13.,24.5):
                for k in range(7):
                    b(86.85,t-2.23+k*.72,2.36,.16,.32,4.77,"oak")
                b(86.84,t,3.19,1.14,5.18,.23,"cedar")
                b(87.41,t,3.14,.19,5.02,.079,"glow")
    m.floor(78.86,92.,-38.,29.5,"service",.039,.34)

