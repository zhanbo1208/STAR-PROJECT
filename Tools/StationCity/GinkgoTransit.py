"""A22 west local train and its pedestrian interchange. Units are metres."""
from math import pi, tau, sin, cos
from mathutils import Vector
import GinkgoLayout as L


def car(m):
    """Bidirectional low-floor consist. Only the negative-X face opens onto the platform."""
    b=m.b
    top=L.floor
    m.curved(0,0,.135,3.203,17.406,.098,.411,"hull",True)
    m.curved(0,0,top-.003,3.144,17.25,.014,.401,"rope")
    m.curved(0,0,2.929,3.25,17.408,.486,.45,"chalkstone",True)
    m.curved(0,0,2.701,3.247,17.38,.118,.423,"sea")
    m.curved(0,0,2.615,3.135,17.16,.118,.391,"oak")
    m.curved(0,0,3.176,2.857,15.72,.109,.491,"hull")
    for side in (-1,1):
        # A continuous outer band follows the rounded observation ends.
        y=side*8.268
        m.curved(0,y,.67,3.211,1.05,1.119,.45,"chalk",True)
        m.curved(0,y,.499,3.24,1.041,.119,.44,"saffron")
        m.curved(0,y,.33,3.184,1.052,.211,.42,"hull")
        m.curved(0,y,1.88,3.067,.983,1.336,.417,"window",True)
        m.curved(0,y,2.524,3.168,1.002,.205,.411,"sea")
        for x in (-1.034,0,1.034):
            b(x,side*8.748,1.886,.081,.077,1.37,"hull",False,.029)
        b(0,side*8.8,2.528,1.51,.033,.046,"lamp")
        for z in (.283,1.184,2.44):
            m.curved(0,y,z,3.156,1.07,.048,.409,"bronze")
        b(0,side*8.809,.873,.987,.028,.246,"sea",False,.014)
        for k in range(-3,4):
            b(.115*k,side*8.827,.876,.053,.012,.133,"brass")
        for x in (-1.214,1.214):
            m.strip((x,side*8.74,1.217),(x,side*8.74,2.492),.036,"brass",12)
        for x in (-.998,.998):
            b(x,side*8.796,.901,.632,.037,.208,"sea",False,.018)
            b(x,side*8.825,.901,.479,.022,.092,"milk",False,.01)
            b(x,side*8.819,.706,.174,.026,.048,"glow")
        for z in (1.32,2.266):
            m.strip((-1.31,side*7.75,z),(1.31,side*7.75,z),.027,"brass")
        b(side*.702,0,2.56,.219,15.9,.064,"bronze")
        b(side*.702,0,2.518,.145,15.78,.033,"milk")
        b(side*1.351,0,2.412,.211,15.8,.278,"plaster",False,.081)
        m.strip((side*1.119,-7.8,2.233),(side*1.119,7.8,2.233),.029,"brass")
        for y in (-6.92,-4.66,-3.15,-1.42,1.42,3.15,4.66,6.92):
            m.strip((side*1.11,y,2.236),(side*1.357,y,2.48),.021,"bronze")
        for k in range(-5,6):
            y=k*1.308
            if abs(abs(y)-L.offset)<1.28:continue
            for dy in (-.319,.319):
                m.strip((side*1.11,y+dy,2.24),(side*1.11,y+dy,2.11),.016,"cedar")
                m.hoop(side*1.11,y+dy,2.075,.072,.012,"bronze",pi/2,16)
        for y in (-L.offset,L.offset):
            if side<0:
                # Matching open thresholds, with the door leaves retracted inside the pockets.
                for s in (-1,1):
                    edge=y+s*L.door
                    b(-1.513,edge,1.381,.218,.112,2.405,"sea",True,.045)
                    b(-1.644,edge,1.292,.042,.045,2.117,"aqua")
                    m.strip((-1.29,edge,.216),(-1.29,edge,2.367),.033,"brass")
                    b(-1.323,edge,1.174,.121,.126,.227,"hull",False,.032)
                    b(-1.248,edge,1.213,.021,.065,.082,"glow")
                b(-1.435,y,2.466,.447,2.08,.32,"sea")
                b(-1.671,y,2.387,.036,1.682,.037,"milk")
                for s in (-1,1):
                    b(-1.643,y+s*1.181,.648,.033,.104,1.04,"sea")
                    for z in (.452,.764):b(-1.664,y+s*1.181,z,.018,.107,.068,"saffron")
                b(-1.544,y,.099,.311,2.014,.185,"bronze",True)
                b(-1.648,y,.196,.088,1.993,.014,"saffron")
                b(-1.750,y,.045,.119,2.01,.088,"bronze",True)
                for i in range(4):b(-1.403-i*.058,y,.193,.014,1.925,.008,"fog")
            else:
                b(1.513,y,1.351,.207,2.07,2.345,"sea",True,.038)
                for s in (-1,1):
                    m.arch(1.402,y+.498*s,1.623,.034,.791,1.308,.177,"window")
                    b(1.407,y+s*.57,.654,.044,.288,.068,"saffron")
                b(1.395,y,1.421,.033,.053,2.257,"bronze")
                m.strip((1.12,y,.188),(1.12,y,2.34),.037,"brass")
        a,c=L.offset-L.door,L.offset+L.door
        for u,v,n in [(-7.912,-c,2),(-a,a,4),(c,7.912,2)]:
            center=(v+u)*.5
            x=side*1.513
            b(x,center,.514,.211,v-u,.768,"chalkstone",True)
            b(x+side*.109,center,.634,.038,v-u,.133,"saffron")
            b(x,center,2.381,.212,v-u,.556,"chalkstone",True)
            b(x,center,.929,.311,v-u,.084,"oak",False,.023)
            m.hit(x,center,1.53,.169,v-u,1.211)
            for i in range(n+1):
                y=u+(v-u)*i/n
                b(x,y,1.529,.191,.103,1.264,"hull",False,.031)
                if i==n:continue
                y+=(v-u)/n*.5
                for s in (-.316,.316):
                    b(1.115*side,y+s,.686,.598,.604,.147,"indigo",False,.067)
                    b(1.343*side,y+s,1.053,.149,.607,.656,"mossstone",False,.073)
                    b(1.315*side,y+s,1.336,.177,.516,.192,"linen",False,.072)
            m.hit(side*1.098,center,.772,.63,v-u,1.167)
            b(side*1.143,center,.398,.468,v-u,.458,"walnut")
            b(side*.891,center,.316,.048,v-u,.042,"lamp")
            for y in (u+.1,v-.1):
                m.strip((side*.861,y,.839),(side*1.322,y,.839),.034,"oak")
        b(.579*side,0,top+.006,.022,15.477,.006,"brass")
    return m


def track_end(m):
    # Buffer terminates the rails north of the pedestrian crossing. No rail,
    # sleeper or buffer geometry protrudes through the public walking path.
    b=m.b
    x=L.track
    for s in (-1,1):
        b(x+s*.732,(L.end+29.19)/2,.018,.141,29.19-L.end,.071,"basalt")
        b(x+s*.732,(L.end+29.19)/2,.068,.071,29.19-L.end,.038,"fog")
        for y in (L.end+.175,):
            b(x+s*.825,y,.355,.267,.346,.704,"basalt",True,.046)
            b(x+s*.825,y-.058,.516,.221,.347,.154,"saffron")
    for i in range(65):
        b(x,L.end+.225+i*.68,-.004,3.084,.112,.057,"hull")
    b(x,L.end+.177,.732,2.921,.241,.229,"sea",True,.041)
    b(x,L.end+.052,.738,2.53,.037,.066,"glow")
    # Seal both sides of the reversing pocket without obstructing the crossing.
    b(x,-15.06,1.086,3.91,.115,2.17,"sea",True)
    b(x,-15.06,2.177,3.91,.14,.039,"saffron")
    b(19.473,7.15,1.74,.143,44.45,3.51,"hull",True)
    b(19.386,7.15,1.243,.043,44.45,.11,"brass")


def leaf_mark(m,x,y,z,r):
    # Brass ginkgo inlay. The path enters the leaf stem from the rail side.
    p=Vector((x+r*.39,y,z))
    for i in range(40):
        def tip(u):
            a=1.11*u
            reach=r*(1.-.07*u*u-.15*max(0.,1.-abs(u)*11.)+.012*cos(21*u))
            return p+Vector((-reach*cos(a),reach*sin(a),.0))
        t=2.*i/40-1
        v=len(m.vertices)
        m.vertices.extend((p,tip(t+.05),tip(t)))
        m.face([v,v+1,v+2],"brass" if (i//2)%2 else "glint")
    m.strip((x+.35*r,y,z),(x+.81*r,y+.031*r,z),r*.019,"brass",8)


def route(m,points,width,kind,z=.019):
    for (x,y),(u,v) in zip(points,points[1:]):
        assert abs(x-u)<.0001 or abs(y-v)<.0001
        m.b((x+u)*.5,(y+v)*.5,z,abs(u-x) or width,abs(v-y) or width,.006,kind)


def iris(m,x,y,z,r):
    # Recessed ceiling lamp, deep radial baffles and light between two oak rims.
    m.cylinder(x,y,[(z+.211,r*1.029),(z+.446,r*1.06)],"hull",88)
    for i in range(64):
        a=tau*i/64
        m.b(x+.839*r*cos(a),y+.839*r*sin(a),z+.173,.36*r,.041,.132,
            "cedar" if i%3 else "oak",False,0.,a)
    for f,k,t in ((1.016,"sea",.066),(.998,"brass",.03),(.945,"lamp",.026),
                  (.693,"brass",.051),(.646,"sea",.077),(.613,"milk",.031)):
        m.hoop(x,y,z+.084,r*f,t,k,segments=88)
    m.cylinder(x,y,[(z+.131,r*.604),(z+.175,r*.624)],"milk",72)
    m.hoop(x,y,z+.099,r*.234,.021,"bronze",segments=64)
    for i in range(12):
        a=tau*i/12
        m.strip((x+.234*r*cos(a),y+.234*r*sin(a),z+.104),
                (x+.628*r*cos(a),y+.628*r*sin(a),z+.104),.012,"bronze",6)
    m.cylinder(x,y,[(z+.056,r*.156),(z+.069,r*.195),(z+.118,r*.224)],"brass",48)
    m.cylinder(x,y,[(z+.031,r*.123),(z+.059,r*.151)],"sea",48)


def bench(m,y):
    # A wall-side seat bay. No foliage, legs or handles in the public rectangle.
    b=m.b
    m.arch(8.523,y,1.668,.186,4.067,3.216,.342,"plaster")
    m.arch(8.654,y,1.68,.113,3.904,3.021,.326,"walnut")
    for i in range(28):
        b(8.739,y+(i-13.5)*.126,1.734,.069,.072,2.727,"oak" if i%4 else "cedar")
    m.curved(8.975,y,.227,.771,2.317,.411,.146,"sea",True)
    b(9.366,y,.165,.019,2.038,.041,"lamp")
    for i in range(-1,2):
        yy=y+i*.708
        b(9.048,yy,.485,.655,.679,.143,"mossstone",False,.064)
        b(8.851,yy,.858,.172,.68,.608,"indigo",False,.069)
        for dz in (-.214,.214):
            b(8.939,yy,.858+dz,.009,.555,.009,"rope")
        b(9.377,yy,.485,.007,.538,.009,"linen")
        b(8.858,yy,1.181,.135,.63,.04,"brass",False,.018)
    for s in (-1,1):
        v=y+1.51*s
        m.curved(8.959,v,.388,.717,.794,.737,.218,"chalkstone",True)
        m.curved(8.959,v,.663,.736,.812,.059,.221,"brass")
        m.curved(8.959,v,.762,.644,.718,.053,.175,"pebble")
        m.leafy(8.963,v,.782,.377,.694,n=14)
        for i in range(4):m.fern(Vector((8.966,v,.815)),s*.34+1.06*i,.41)
        for i in range(5):
            t=i*2.39
            p=Vector((9.002+.176*cos(t),v+.211*sin(t),1.32+.139*cos(5*t)))
            m.strip((8.959,v,.784),p,.0041,"kelp",5)
            m.blossom(p,.045,"paper" if i%3 else "blush")
        m.sconce(8.784,v,2.213,1)
    b(8.838,y,2.874,.215,2.454,.098,"bronze",False,.034)
    b(8.931,y,2.821,.129,2.325,.029,"lamp")
    # Single brass insignia on the slat wall.
    m.hoop(8.824,y,2.114,.439,.028,"brass",pi/2,52)
    for k in range(13):
        a=(k-6)*.162
        m.strip((8.824,y,1.911),(8.824,y+.397*sin(a),1.921+.473*cos(a)),.011,"glint",8)


def directory(m):
    y=L.cy
    b=m.b
    # Layered arch with a physical diagram of seven bays, canal and three bridges.
    m.arch(8.506,y,1.717,.243,4.934,3.448,.569,"sea")
    m.arch(8.655,y,1.673,.142,4.724,3.18,.494,"brass")
    m.arch(8.742,y,1.673,.135,4.611,3.07,.458,"chalk")
    m.arch(8.829,y,1.682,.094,4.369,2.817,.397,"hull")
    m.hit(8.617,y,1.667,.517,4.866,3.332)
    for s in (-1,1):
        b(8.886,y+2.009*s,1.702,.061,.056,1.766,"lamp",False,.022)
        for j in range(3):
            b(8.893,y+s*(1.58+.092*j),.44,.038,.055,.063,"aqua" if j==0 else "brass")
    b(8.912,y,1.714,.065,3.501,.644,"sea",False,.028)
    b(8.962,y,1.69,.048,3.239,.091,"aqua")
    for i in range(-3,4):
        b(8.973,y+i*.441,1.882,.041,.393,.16,"saffron" if i in (0,-3) else "chalkstone")
    for i in (-1,0,1):
        b(8.998,y+i*1.102,1.674,.054,.069,.253,"glint")
    m.strip((8.972,y-1.323,1.884),(9.067,y-1.323,1.884),.06,"glow",24)
    b(8.929,y,2.919,.274,3.295,.057,"bronze",False,.023)
    b(9.042,y,2.878,.144,3.113,.026,"milk")


def gantry(m,y):
    for s in (-1,1):m.strip((12.03+1.36*s,y,3.61),(12.03+1.36*s,y,3.125),.034,"brass")
    m.b(12.03,y,2.92,3.86,.173,.566,"sea",False,.065)
    m.b(12.03,y,2.648,3.655,.18,.033,"saffron")
    m.b(12.03,y,2.606,2.841,.082,.036,"milk")
    for s in (-1,1):m.b(12.03+s*1.764,y,2.935,.049,.188,.341,"brass")


def commons(m):
    x,y=L.cx,L.cy
    b=m.b
    # No podium or furniture at the hub. The bronze floor is inset into the
    # existing flat collision surface. An independent lane follows all four doors.
    m.curved(x,y,.004,4.757,5.473,.019,.632,"bronze")
    m.curved(x,y,.012,4.679,5.386,.016,.569,"plaster")
    m.cylinder(x,y,[(.021,1.625),(.024,1.623)],"sea",96)
    m.cylinder(x,y,[(.025,1.424),(.027,1.421)],"mossstone",96)
    for r,kind in [(1.599,"brass"),(1.479,"glint"),(1.221,"brass")]:
        m.hoop(x,y,.031,r,.011,kind,segments=96)
    leaf_mark(m,x,y,.035,1.134)
    iris(m,x,y,3.018,2.214)
    m.cylinder(x,y,[(3.322,2.268),(3.655,2.348)],"hull",88)
    directory(m)
    for yy in L.seats:bench(m,yy)
    # Public and service passages are separate. Keep the existing pipe crossing
    # at the head of the platform open and retain sightlines through the slots.
    for a,c in [(-15.99,-2.889),(-2.889,4.2),(4.2,12.6),(12.6,21.),(21.,28.9)]:
        mid=(a+c)*.5
        b(8.481,mid,.491,.177,c-a,.985,"hull",True)
        b(8.479,mid,3.10,.173,c-a,1.117,"sea",True)
        b(8.469,mid,1.694,.11,c-a,1.75,"window",True)
        b(8.58,mid,.928,.133,c-a,.107,"oak")
        if a< -3:continue
        b(8.618,mid,2.51,.058,c-a-.32,.058,"lamp")
        for i in range(6):
            v=a+(i+.5)*(c-a)/6
            b(8.591,v,1.707,.174,.105,1.623,"bronze",False,.032)
            b(8.591,v,.516,.059,.082,.586,"brass")
    for yy in (-13.18,2.991,14.91):gantry(m,yy)
    for yy in (-.18,7.25,15.73,23.9):
        m.curved(9.066,yy,.28,.935,2.866,.544,.248,"plaster",True)
        m.curved(9.066,yy,.563,.791,2.71,.052,.196,"pebble")
        for i in range(-3,4):m.leafy(9.066,yy+i*.34,.579,.399,.61,n=10)
    for i,yy in enumerate(L.stops):
        # Door cues, set back from the retracting pocket and from the lane.
        for s in (-1,1):
            b(15.332,yy+s*.964,.022,.789,.089,.012,"glint")
            b(15.332,yy+s*1.114,.022,.789,.079,.012,"sea")
        for j in range(5):
            b(15.544,yy+(j-2)*.303,.018,.123,.198,.016,"milk")
        for s in (-1,1):
            b(14.972,yy+s*1.159,.044,.606,.072,.017,"glint")
    # Direction stripe between landing, station exit and the stair. No tracks cross it.
    for d,k,w in [(0.,"saffron",.103),(.118,"brass",.036)]:
        route(m,[(12.44+d,y-2.74),(12.44+d,L.cross+d),(22.51+d,L.cross+d),
                 (22.51+d,-25.54-d),(21.61,-25.54-d)],w,k,.025)
        route(m,[(12.44+d,y+2.74),(12.44+d,26.82)],w,k)
    # Carry the turn through both changes of direction with flush arrows.
    for xx in (15.25,18.25,21.25):
        for s in (-1,1):
            b(xx,L.cross-.279+s*.116,.026,.298,.074,.012,"glint",False,0.,-s*.791)
    for yy in (-20.22,-22.26,-24.30):
        for s in (-1,1):
            b(22.161+s*.115,yy,.025,.325,.072,.012,"glint",False,0.,s*.784)
    for xx in (13.51,15.01,16.51,18.01,19.51,21.01):
        for s in (-1,1):
            b(xx,L.cross+.644*s,.023,.49,.079,.012,"milk")
    for s in (-1,1):
        for yy in (-13.24,-15.29,-17.34):
            b(11.987+s*.125,yy,.028,.342,.071,.01,"glint",False,0.,s*.72)
    # Wrap the stair return in a warm coved lining. Wayfinding is flush with the wall.
    for i in range(33):
        yy=-26.976+.31*i
        if yy+.15<L.cross-L.link_half:
            b(23.001,yy,1.821,.077,.282,3.61,"walnut" if i%4 else "oak")
    for z in (.283,3.101):b(22.933,-23.53,z,.092,7.04,.057,"lamp")
    for sign in (-1,1):
        yy=L.cross+sign*L.link_half
        b(23.058,yy,1.71,.31,.133,3.46,"sea",False,.042)
        b(22.897,yy,1.59,.028,.073,2.82,"aqua")
    b(23.062,L.cross,3.271,.314,3.32,.822,"sea",True)
    b(23.055,L.cross,2.841,.29,3.26,.046,"milk")
    for yy in (-25.2,):
        m.arch(22.903,yy,1.858,.132,2.733,1.724,.251,"chalk")
        m.arch(22.803,yy,1.858,.089,2.57,1.534,.19,"sea")
        b(22.732,yy,1.31,.043,2.067,.041,"saffron")
    # Stair entrance frame, outside the 1.55 m landing.
    for yy in (-26.515,-23.885):
        b(21.48,yy,1.59,.126,.156,3.244,"plaster",False,.033)
        b(21.532,yy,1.64,.057,.087,2.812,"lamp")
    b(21.453,-25.2,3.023,.192,2.742,.462,"sea",False,.051)
    b(21.456,-25.20,2.771,.149,2.468,.05,"glow")
    return m


def exchange(m):
    """Repeatable gallery bay. A clear centre aisle joins the two tangents."""
    b=m.b
    d,h=L.link_length,L.link_half
    b(0,0,-.103,d,2*h+.24,.20,"service")
    # Keep visible panels flush but let the support boxes overlap. A radial
    # line trace exactly on two coincident end faces may reject both hits.
    m.hit(0,0,-.103,d+.12,2*h+.24,.20)
    b(0,0,3.324,d,2*h+.24,.19,"sea",True)
    for s in (-1,1):
        b(0,s*(h+.06),1.61,d,.12,3.24,"hull",True)
        b(0,s*(h-.043),.476,d,.084,.935,"sea")
        b(0,s*(h-.1),.207,d,.049,.036,"lamp")
        b(0,s*(h-.1),.911,d,.099,.063,"bronze")
        m.strip((-d/2,s*1.402,.998),(d/2,s*1.402,.998),.043,"oak",12)
        b(0,s*1.224,.005,d,.049,.012,"brass")
        b(0,s*.187,.005,d,.065,.012,"saffron" if s>0 else "aqua")
        b(0,s*.787,3.17,d,.772,.09,"walnut")
        b(0,s*.431,3.099,d,.056,.041,"milk")
    for i in range(6):
        x=d*((i+.5)/6-.5)
        b(x,0,3.172,d/6-.064,.735,.082,"grid")
        for s in (-1,1):
            b(x,s*1.565,1.943,d/6-.076,.064,1.982,"plaster" if i not in (1,4) else "oak",False,.029)
            b(x,s*1.509,2.871,d/6-.18,.079,.051,"glow")
            b(x,s*1.5,.989,.044,.189,.047,"brass")
            # Chamfered frames follow the ceiling and pick up a brass return.
            for t,w,k in [(0,.164,"sea"),(.105,.036,"brass")]:
                xx=x-d/12+.09+t
                b(xx,s*1.527,1.244,w,.145,2.483,k)
                m.beam((xx,s*1.523,2.444),(xx,s*.951,3.101),w,.138,k)
                b(xx,s*.476,3.101,w,.952,.138,k)
            for t in (-1,1):
                b(x,s*.638+t*.094,.009,.313,.061,.013,"glint" if s>0 else "aqua",False,0,s*t*.754)
    return m


def garden_gate(m):
    """Crossline A, on the Glass Garden tangent. The +X door is 3.8 m wide."""
    x=L.garden
    b=m.b
    # The chord is about 19 mm above the tangent at this landing.
    m.curved(x,0,.022,3.52,4.46,.026,.381,"bronze")
    m.curved(x,0,.033,3.447,4.358,.018,.364,"sea")
    for r in (1.07,1.146):m.hoop(x,0,.053,r,.009,"glint",segments=80)
    leaf_mark(m,x,0,.054,.906)
    for s in (-1,1):
        b(104.18,s*2.461,1.857,.352,.416,3.765,"sea",True,.083)
        b(103.983,s*2.461,1.854,.079,.128,2.515,"milk",False,.036)
        for z in (.576,.742,3.21):
            b(104.18,s*2.461,z,.393,.473,.067,"saffron")
        b(102.933,s*2.435,3.585,2.774,.264,.294,"sea",False,.046)
        b(102.927,s*2.415,3.434,2.551,.081,.036,"lamp")
        m.beam((104.068,2.42*s,2.529),(102.591,2.42*s,3.591),.124,.139,"oak")
    for i in range(13):
        xx=101.617+i*.201
        b(xx,0,3.813,.114,4.896,.121,"oak" if i%4 else "bronze")
    b(104.14,0,3.627,.437,5.265,.466,"sea",False,.088)
    b(104.102,0,3.375,.311,4.211,.041,"glow")
    b(101.691,0,3.155,.247,4.961,.837,"hull",False,.084)
    for s in (-1,1):
        b(101.693,2.199*s,3.124,.281,.041,.525,"brass")
        for j in range(2):b(101.701,s*(2.316+.052*j),3.124,.281,.023,.264,"glow")
    b(101.696,0,2.725,.199,4.453,.039,"saffron")
    iris(m,x+.625,0,3.28,.978)
    return m


def screen(m):
    """Fixed platform rails. Opposing sliding leaves run outside the train envelope."""
    b=m.b
    x=15.57
    edges=[-15.06]+[y+d for y in L.stops for d in (-1.029,1.029)]+[29.39]
    for a,c in zip(edges[::2],edges[1::2]):
        y=(a+c)/2
        b(x,y,.224,.098,c-a,.45,"sea")
        b(x,y,.465,.078,c-a,.054,"brass")
        b(x,y,1.097,.091,c-a,.072,"oak")
        b(x,y,1.037,.054,c-a,.035,"lamp")
        m.hit(x,y,1.30,.087,c-a,2.6)
        for i in range(1,int(c-a)):
            b(x,y-(c-a)/2+i*(c-a)/int(c-a),.779,.058,.052,.59,"bronze")
    for y in L.stops:
        for s in (-1,1):
            b(x,y+1.083*s,1.236,.094,.109,2.467,"sea")
            b(x-.049,y+1.083*s,1.895,.014,.043,.795,"aqua")
        b(x,y,2.503,.121,2.279,.147,"sea",True)
        b(x,y,2.413,.105,1.793,.018,"milk")
    return m


def shutter(m):
    b=m.b
    b(0,0,.541,.059,1.014,1.064,"sea")
    b(0,0,2.252,.061,1.014,.356,"sea")
    for s in (-1,1):
        b(0,s*.485,1.567,.075,.047,1.039,"brass")
        b(s*.033,0,.699,.013,.883,.076,"saffron")
        b(s*.035,0,2.208,.012,.671,.028,"lamp")
    m.hit(0,0,1.209,.064,1.018,2.418)
    return m


def bore(m):
    # A 12 m prefabricated gallery with track, inspection lights, cable trays
    # and closely spaced portal frames that make speed legible from a seat.
    b=m.b
    b(0,0,-.22,4.83,12.066,.185,"hull",True)
    b(0,0,3.57,4.85,12.065,.138,"navy")
    for i in range(20):
        b(0,-5.7+i*.6,-.035,3.14,.136,.09,"hull")
    for s in (-1,1):
        b(s*.732,0,.037,.137,12.052,.084,"fog")
        b(s*2.37,0,1.705,.145,12.065,3.805,"basalt")
        for z in (.487,2.977):
            b(s*2.213,0,z,.11,12.021,.126,"bronze")
        for i in range(5):
            b(s*2.332,0,.89+i*.299,.098,11.992,.124,"hull")
        for y in (-4.5,-1.5,1.5,4.5):
            b(s*2.155,y,1.654,.168,.177,3.64,"sea")
            b(s*2.061,y,1.717,.026,.109,1.63,"fog")
            b(s*1.55,y,3.414,1.266,.186,.14,"hull")
        b(s*2.142,0,1.879,.092,1.77,1.199,"sea")
        for i in range(3):
            b(s*2.082,-.446+i*.441,1.882,.018,.097,.743,"aqua" if s<0 else "glow")
        b(s*2.041,0,.52,.024,11.946,.047,"lamp")
        b(s*2.185,0,2.726,.085,10.716,.061,"milk")
    return m


def end_stop(m):
    b=m.b
    b(17.49,27.86,1.75,4.61,.254,3.655,"sea",True)
    for s in (-1,1):
        b(17.49+s*.782,25.1,.513,.466,2.232,1.07,"bronze",True)
        for z in (.514,.897):
            b(17.49+s*.782,23.965,z,.371,.044,.108,"saffron")
    b(17.49,24.2,1.077,2.6,.477,.287,"hull",True)
    b(17.49,23.937,1.077,2.492,.058,.109,"glow")
    return m


def wayside(m):
    b=m.b
    # West stair ascends away from the tracks. The narrow upper pavilion
    # occupies just the north frontage, between the address and the next block.
    x0=L.length("WestStair")
    x1=x0+6.72
    b(10.167,0,-.103,18.74,58.8,.202,"service",True)
    for x in (.891,19.539):
        b(x,0,1.831,.165,58.796,3.723,"sea",True)
    for y in (-29.32,29.32):
        b(8.229,y,1.795,14.567,.137,3.71,"hull",True)
        for z in (.282,2.868):b(8.23,y*.997,z,14.44,.109,.049,"lamp")
    for s in (-1,1):
        b(17.49+s*.732,0,.046,.134,58.8,.079,"fog")
    for i in range(84):b(17.49,-29.05+i*.70,-.01,3.19,.137,.069,"hull")
    for j in range(24):
        x=x0+(j+.5)*.28
        z=4.2-(j+1)*.175
        b(x,-25.2,z-.117,.281,2.392,.226,"sea",True)
        b(x,-25.2,z-.012,.288,2.32,.024,"fog")
        b(x-.12,-25.2,z+.002,.052,2.3,.015,"saffron")
        if not j%3:b(x+.145,-25.2,z-.093,.017,2.23,.022,"milk")
    for y in (-26.38,-24.02):
        m.beam((x0+.02,y,3.975),(x1-.05,y,-.19),.158,.21,"hull")
        for j in range(13):
            b(x0+j*.56,y,4.516-.35*j,.074,.094,1.354,"hull",True)
        m.strip((x0,y,5.15),(x1,y,.952),.049,"oak")
        m.strip((x0,y,4.74),(x1,y,.543),.028,"brass")
        b(8.28,y,4.69,6.79,.127,1.065,"sea",True)
        b(8.28,y,5.26,6.88,.153,.077,"oak")
        b(8.28,y,5.16,6.82,.129,.042,"lamp")
    b(x1+.1,-25.2,4.751,.112,2.456,1.184,"sea",True)
    b(x1+.1,-25.2,5.353,.145,2.468,.069,"brass")
    # Finish the edges of the cut with a thin lip and a well-lit shelter.
    for x,w,y,d in [(3.12,3.36,-25.2,2.4),(12.26,1.48,-25.2,2.4),
                    (7.22,11.56,-27.7,2.6),(7.22,11.56,-21.5,5.)]:
        b(x,y,4.133,w,d,.134,"plaster",True)
    for y in (-28.34,-20.15):
        for x in (2.08,12.621):
            m.cylinder(x,y,[(4.2,.216),(4.54,.192),(4.69,.14),(8.09,.14)],"sea",16)
            m.hit(x,y,6.134,.302,.3,3.89)
            m.cylinder(x,y,[(4.576,.215),(4.694,.215)],"brass",16)
        b(7.35,y,7.891,11.179,.417,.513,"sea",False,.036)
        b(7.35,y,7.585,10.516,.174,.059,"milk")
    m.curved(7.351,-24.27,8.237,12.141,9.39,.327,.782,"oak")
    m.curved(7.351,-24.27,8.437,12.276,9.521,.109,.817,"brass")
    for i in range(24):
        b(7.35,-27.96+i*.32,8.016,10.589,.123,.172,"cedar")
    iris(m,6.976,-24.352,7.516,1.857)
    for y in (-13.86,-5.36,3.14,11.64,20.14,26.66):
        b(8.319,y,1.758,.418,.474,3.519,"sea",True,.05)
        b(8.538,y,2.032,.039,.101,1.911,"milk")
        b(8.316,y,.442,.439,.498,.129,"brass")
        b(4.463,y,1.694,6.959,.116,3.416,"navy",True)
        for z in (.397,2.982):
            b(4.48,y-.079,z,6.871,.129,.055,"lamp")
        m.curved(8.907,y,.291,.762,2.913,.58,.227,"plaster",True)
        for i in range(-3,4):m.leafy(8.901,y+.372*i,.581,.49,.863,n=10)
    b(15.57,-22.23,.524,.095,14.34,1.059,"sea",True)
    b(15.57,-22.23,1.087,.095,14.34,.071,"brass")
    m.hit(15.57,-22.23,1.53,.095,14.34,2.94)
    b(8.31,6.53,1.699,.211,45.549,3.39,"sea",True)
    for i in range(54):
        y=-15.532+i*.835
        b(8.441,y,1.867,.089,.759,2.873,"cedar" if i%3 else "oak")
        b(19.399,y,1.789,.085,.035,2.874,"brass")
    for i in range(7):
        y=(i-3)*8.4
        if i:b(10.264,y,3.608,18.668,8.394,.172,"hull")
        else:b(15.565,y,3.608,7.784,8.394,.172,"hull")
        for x in (13.6,18.99,9.324):
            if not i and x<12:continue
            b(x,y,3.493,.284,7.521,.075,"bronze")
            b(x,y,3.447,.126,7.26,.03,"milk")
    for y in L.stops:
        for s in (-1,1):b(15.167,y+s*.964,.016,.751,.071,.014,"glint")
        for j in range(5):b(15.15,y+(j-2)*.303,.014,.163,.196,.019,"milk")
    route(m,[(11.831,26.),(11.831,-22.136),(13.417,-22.136),(13.417,-25.2),(11.634,-25.2)],.096,"saffron")
    b(14.917,0,.012,.073,58.501,.02,"brass")
    for y in (-14.35,2.981,14.927):gantry(m,y)
    return m

