"""Civilian MYS 04 fitting-out berth. Coordinates relative to the hull.
The gallery is on the -X side. Leave the entire near side open at eye height.
"""
from math import sin,cos,tau,pi,sqrt
from Ginkgo import Model


def rail(m,x,a,b,z,step=1.71):
    for h in (.514,1.026):
        m.b(x,(a+b)/2,z+h,.046,b-a,.053,"saffron")
    n=max(2,round((b-a)/step))
    for i in range(n+1):
        m.b(x,a+(b-a)*i/n,z+.522,.057,.069,1.054,"saffron")


def locker(m,x,y,z,w,colour):
    m.b(x,y,z+w*.614,.807,w,1.22*w,colour)
    m.b(x-.418,y,z+w*.614,.039,w*.91,1.11*w,"service")
    m.b(x-.451,y-w*.327,z+.65*w,.045,.053,.308,"saffron")
    for i in range(3):
        m.b(x-.452,y+w*.107,z+(.224+i*.084)*w,.034,.414*w,.028,"ink")
    m.b(x-.452,y,z+1.009*w,.042,.247,.069,"lamp" if y%3>1.4 else "aqua")


def berth():
    m=Model(9103)
    b=m.b
    # Braced portal frames and running rails. Two chords and triangular webs
    # leave views of the planet between bays instead of enclosing it in a box.
    for j,y in enumerate((-63,-45,-27,-9,18,34,50)):
        def arch(i,r,t):
            a=pi*i/26
            return r*cos(a),y+t,22.11+.645*r*sin(a)
        for s in (-1,1):
            x=s*19.45
            b(x,y,7.41,.394,1.067,30.88,"hull")
            for dx in (-.554,.554):
                b(x+dx,y,7.413,.169,1.388,30.88,"fog")
                for dy in (-.644,.644):
                    b(x+dx,y+dy,7.415,.228,.163,30.91,"service")
            for i in range(10):
                z=-7.567+2.983*i
                m.beam((x-.513,y-.703,z),(x+.513,y-.703,z+1.497),.129,.116,"bronze",0.)
                m.beam((x+.513,y-.703,z+1.497),(x-.513,y-.703,z+2.983),.129,.116,"bronze",0.)
                b(x,y,z,1.544,1.708,.249,"service")
                if not i%3:b(x-.835,y,z+.092,.069,.755,.179,"lamp")
            b(x,y,21.663,2.17,1.869,1.113,"clay")
            m.beam((x,y,15.122),(s*13.918,y,23.91),.537,.595,"fog",0)
            b(s*18.29,y,19.744,3.96,1.24,.371,"hull")
        for i in range(26):
            for r in (18.914,20.131):
                m.beam(arch(i,r,0),arch(i+1,r,0),.703,.266,"fog" if r<20 else "service",0.)
            m.beam(arch(i,18.93,0),arch(i+1,20.12,0),.155,.167,"chalk",0.)
            m.beam(arch(i+1,18.93,0),arch(i+1,20.12,0),.152,.166,"bronze",0.)
            if i%2==1:m.beam(arch(i,18.74,0),arch(i+.61,18.74,0),.172,.091,"milk",0.)
    for x,z in ((-11.74,32.46),(0,34.48),(11.74,32.46),(19.47,16.88),(19.47,7.34)):
        b(x,-6.5,z,.442,115.,.431,"hull")
        for i in range(19):
            b(x,-60.73+i*6.,z-.24,.263,2.511,.108,"lamp")
    # Service gallery behind the hull, connected to the portal frame.
    for i in range(16):
        y=-62.25+i*7.47
        for j in range(3):
            z=-4.21+j*7.664
            b(22.87,y,z,5.13,7.448,.465,"hull")
            b(20.254,y,z,.22,7.462,.348,"fog")
            b(20.122,y,z-.084,.076,4.37,.066,"lamp")
            rail(m,20.284,y-3.71,y+3.71,z+.168)
            b(23.63,y,z+2.,1.07,7.08,3.88,"service")
            for k in (-1,0,1):
                locker(m,22.691,y+2.084*k,z+.22,1.356,"fog" if j%2 else "bronze")
            for h,r,kind in ((3.01,.307,"copper"),(3.578,.159,"fog")):
                m.strip((21.792,y-3.77,z+h),(21.792,y+3.77,z+h),r,kind,10)
                m.strip((21.792,y-3.38,z+h),(21.792,y-3.163,z+h),r+.092,"hull",10)
        m.beam((21.321,y-3.736,10.829),(21.321,y+3.734,19.71),.314,.339,"fog",0.)
        b(21.321,y+3.754,5.48,.319,.449,28.52,"hull")
    # Lit work pits, cradles and staging decks underneath the keel.
    for i in range(15):
        y=-61.56+i*8.13
        for k in range(7):
            b(-20.21+k*6.21,y,-7.76,6.198,8.111,.482,"service" if k%3 else "hull")
        b(0,y,-4.683,16.63,3.016,5.588,"hull")
        b(0,y,-1.79,12.1,3.71,.54,"basalt")
        for s in (-1,1):
            m.beam((8.08*s,y,-7.47),(10.34*s,y,2.374),1.581,1.24,"fog",0.)
            b(10.4*s,y,2.301,2.246,2.046,.872,"hull")
            b(10.4*s,y,1.913,2.361,2.083,.193,"saffron")
        b(-10.26,y,-7.248,4.38,2.922,.576,"bronze")
        b(-8.67,y+3.832,-4.81,1.216,4.556,4.958,"sea")
        for j in range(3):
            locker(m,-9.68,y+2.39+j*1.42,-7.43,1.277,"fog")
        b(-10.38,y+3.878,-3.014,2.567,4.46,.225,"hull")
        b(-11.498,y+3.882,-3.217,.204,3.427,.145,"lamp")
        for x in (-21.36,-18.94,-14.58,-13.09):
            b(x,y,-7.509,.088,8.08,.025,"saffron" if x<-18.99 else "chalk")
        x=-16.22 if i%2 else -19.12
        b(x,y,-7.054,2.197,4.21,.368,"saffron")
        for j in (-1,1):
            for s in (-1,1):
                m.strip((x+s*.892,y+j*1.192,-7.247),(x+s*1.223,y+j*1.192,-7.247),.263,"basalt",10)
            b(x,y+j*.946,-6.183,1.905,1.81,1.357,"fog" if j<0 else "clay")
            for t in (-.51,.51):
                b(x,y+j*.946+t,-6.174,1.932,.083,1.395,"hull")
    return m


def fittings():
    m=Model(2997)
    b=m.b
    # Between pairs of frames, three staggered walkways sit just inside the
    # skin. Couplings bridge the pressure rings and remain visible in silhouette.
    for j in range(16):
        y=-42+j*4
        for k,(x,z) in enumerate(((-9.37,2.43),(-10.74,5.96),(-10.16,9.286))):
            b((x-7.63)/2,y,z,abs(x+7.47),3.58,.128,"service")
            b(x,y,z,.176,3.58,.192,"saffron")
            rail(m,x+.047,y-1.773,y+1.773,z+.051,1.291)
            b(x+.383,y,z-.171,.148,2.56,.087,"lamp")
            b(x+1.744,y,z+1.465,.13,3.678,2.575,"basalt")
            for i in range(-1,2):
                locker(m,x+1.051,y+1.122*i,z+.143,1.03,"bronze" if (j+k)%2 else "chalk")
            for t in range(3):
                b(x+.665,y,z+1.763+t*.181,.11,3.923,.112,("copper","saffron","fog")[t])
            if (j+k)%4==1:
                for t in (-.221,.221):b(x-.14,y+.72+t,z+1.737,.066,.068,3.496,"saffron")
                for n in range(11):b(x-.17,y+.72,z+.252+n*.305,.063,.512,.051,"bronze")
            if (j+k)%5==2:
                # Soft insulation blankets stretched between the fastening rails.
                def foil(u,v):
                    d=.047*sin(33*u+6*v)+.051*cos(17*v+7*u)+.044*sin(u*22-v*28)
                    return x+.28+d,y-1.271+2.542*u,z+.29+1.944*v
                m.patch(18,14,foil,"brass",2.542,1.944)
        for i,(x,h,r) in enumerate(((-8.59,1.101,.324),(-8.29,.484,.203),(-9.48,1.737,.193),
                                    (-9.35,10.92,.159),(-7.032,12.486,.17))):
            m.strip((x,y-2,h),(x,y+2,h),r,"copper" if i<3 else "bronze",14)
            for dy in (-1.383,1.177):
                m.strip((x,y+dy,h),(x,y+dy+.093,h),r+.072,"fog",12)
        for k in range(13):
            a=1.718+k*.195
            x,z=12.29*cos(a),6.53+7.91*sin(a)
            b(x,y-2,z,.142,.338,.138,"bronze")
            if k%3==0:b(x-.064,y-2,z+.103,.183,.415,.089,"lamp")
    for s in (-1,1):
        x=s*16.75
        b(x-s*.67,-6,21.89,1.62,112,.133,"hull")
        rail(m,x-s*1.329,-62.,50.,21.939,2.17)
        for j in range(18):
            y=-61.+j*6.17
            b(x-.596,y+2.4,20.742,.137,5.28,.622,"wine")
            m.beam((x-.621,y,20.16),(x-.621,y+2.93,21.43),.163,.159,"clay",0.)
            m.beam((x-.621,y+2.93,21.43),(x-.621,y+5.86,20.16),.163,.159,"clay",0.)
    for y in (-39.,-17.,28.):
        for i in range(14):
            x=-16.572+2.47*i
            b(x,y-.66,22.342,.123,.176,1.535,"bronze")
            b(x+.941,y-.671,22.69,1.46,.152,.101,"saffron")
            b(x,y,23.642,.068,.077,1.216,"saffron")
        for h in (23.733,24.151):b(0,y,h,35.07,.066,.065,"saffron")
        for x in (-11.144,-4.261):
            for s in (-1.,1.):
                u=x+s*1.108
                m.strip((u-.35,y,20.66),(u+.35,y,20.66),.461,"hull",16)
                for n in range(6):
                    q=u-.284+n*.108
                    m.strip((q-.022,y,20.66),(q+.022,y,20.66),.499,"fog",16)
                for t in (-1.,1.):
                    m.strip((u,y+t*.379,20.67),(x+s*.927,y+t*.379,16.117),.031,"basalt",6)
            m.beam((x,y,20.431),(x-.77,y-2.,18.31),.621,.478,"saffron",0.)
            for dx in (-.619,.619):
                m.strip((x+dx,y,21.12),(x+dx-.76,y-2.01,18.21),.105,"fog",10)
        if y==-17.:
            for t in (-3.04,0,3.04):
                m.tube([(-8.+8.64*(u/18-.5),y+t,15.394-1.97*(u/18-.5)**2) for u in range(19)],.073,"bronze",6)
    return m
