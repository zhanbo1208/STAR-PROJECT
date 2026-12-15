"""Walkable Tideport upper floors in native deck metres. See Concepts/Tideport/Upper.
Keep the glass bay dimensions in sync with StationCity.cpp and planting in TideportHalls.cpp.
"""
from math import cos, sin, sqrt, pi, tau, ceil
from Ginkgo import Model

TEA=5.95
SKY=5.32
CX=-8.542
BAYS=(5.97,13.28,20.59)
RADIUS=2.36
JUNCTION=(BAYS[1]+BAYS[2])*.5


def balustrade(m,a,b,rise=0.,wood=False):
    """A continuous grasp rail, lower rails and turned posts. Collision follows the rail."""
    x,y,z=a
    dx,dy=b[0]-x,b[1]-y
    def pt(t,h):
        return x+dx*t,y+dy*t,z+rise*t+h
    for h,r,finish in ((.119,.027,"bronze"),(.42,.018,"brass"),(.77,.017,"brass"),
                       (.98,.019,"brass"),(1.05,.045,"walnut" if wood else "brass")):
        m.strip(pt(0,h),pt(1,h),r,finish,16 if r>.03 else 8)
    n=ceil(sqrt(dx*dx+dy*dy)/.86)
    for j in range(n+1):
        t=j/n
        m.strip(pt(t,.01),pt(t,1.05),.031,"bronze",12)
        for h in (.103,.978):
            m.strip(pt(t,h-.037),pt(t,h+.026),.048,"brass",12)
    m.rises[len(m.colliders)]=rise
    m.hit(*pt(.5,.434),abs(dx)+.101,abs(dy)+.101,1.336)

def stairs(m,x,start,end,top,width,count,landing,wood):
    # The UCX hull spans the *pitch line* of each flight. Tread centres coincide
    # with the supporting plane. No alternating ledges for the moving eye to catch.
    half=width*.5
    rise=top/2
    run=(end-start-landing)/2
    d,h=run/count,rise/count
    assert .28<d<.35 and h/d<.60
    for i in range(2):
        y=start+i*(run+landing)
        z=rise*i
        m.rises[len(m.colliders)]=rise
        m.hit(x,y+run*.5,z+rise*.5-.128,width,run,.256)
        if i:
            m.b(x,y-landing/2,z-.122,width,landing,.244,"planks" if wood else "paving",True)
        for j in range(count):
            v=y+(j+.5)*d
            level=z+(j+.5)*h
            m.b(x,v,level-.147,width,d+.004,.278,"cedar" if wood else "plaster")
            m.b(x,v-.012,level-.019,width,d+.029,.042,"oak" if wood else "paving",False,.009)
            m.b(x,v-d*.5-.009,level+.003,width,.028,.006,"brass")
            for s in (-1,1):
                u=x+s*(half-.109)
                m.b(u,v-d*.5-.007,level-.091,.118,.024,.061,"bronze")
                m.b(u,v-d*.5-.022,level-.091,.092,.012,.033,"lamp")
        for s in (-1,1):
            u=x+s*half
            for k,w,t,mat in ((-.062,.127,.319,"sea"),(.103,.121,.033,"brass"),(-.204,.139,.061,"bronze")):
                m.beam((u,y,z+k),(u,y+run,z+rise+k),w,t,mat,.009)
            balustrade(m,(u,y,z),(u,y+run),rise,wood)
            if i:
                m.b(u,y-landing/2,z-.054,.125,landing,.329,"sea")
                balustrade(m,(u,y-landing,z),(u,y),wood=wood)
            else:
                m.cylinder(u,y,[(0,.108),(.046,.108),(.085,.079),(.38,.076),(.415,.054),(.98,.044),(1.061,.055)],"brass",20)
                m.sphere(u,y,1.066,.068,"walnut" if wood else "bronze")
        # The skirt closes the low crawlspace under the first few steps.
        if not i:
            # The panel must stay below the *low* side of every tread.
            # A solid extrusion underneath, not stacked boxes protruding through the run.
            p,q=.46,4.71
            m.rings([[(x+s*(half-.061),y+t,f*(t*h/d-.182))
                      for s,t in ((-1,p),(1,p),(1,q),(-1,q))] for f in (0,1)],"sea")
            for j in range(6):
                t=p+j*(q-p)/5
                level=t*h/d-.19
                if j:
                    length=(q-p)/5
                    height=(t-length)*h/d-.2
                    m.hit(x,y+t-length/2,height/2,width-.121,length,height)
                for s in (-1,1):
                    u=x+s*(half-.052)
                    m.b(u,y+t,level*.5,.032,.049,level,"bronze")
                    if j in (2,4):
                        m.arch(u+.022*s,y+t-.342,level*.339,.044,.532,.662,.121,"bronze")
                        m.arch(u+.047*s,y+t-.342,level*.339,.023,.472,.594,.098,"jade")
        for s in (-1,1):
            u=x+s*(half-.157)
            m.beam((u,y,z-.23),(u,y+run,z+rise-.23),.135,.178,"hull",.012)
    for s in (-1,1):
        u=x+s*(half-.111)
        m.cylinder(u,start+run+.5*landing,[(0,.109),(.138,.113),(.178,.071),(rise-.47,.075),(rise-.18,.127)],"bronze")
        m.hit(u,start+run+.5*landing,rise/2,.175,.175,rise)


def deck(m,x0,x1,y0,y1,z):
    x,y=(x0+x1)/2,(y0+y1)/2
    w,d=x1-x0,y1-y0
    m.b(x,y,z-.154,w,d,.308,"ceramic",True)
    m.b(x,y,z-.017,w+.008,d+.008,.04,"planks")
    m.b(x,y,z-.286,w+.019,d+.019,.051,"bronze")
    m.b(x,y,z-.06,w+.02,d+.02,.033,"brass")
    m.b(x,y,z-.335,w-.056,d-.056,.06,"walnut")


def paper_lamp(m,x,y,z,top,r=.351):
    m.strip((x,y,z),(x,y,top),.015,"bronze")
    m.cylinder(x,y,[(z+r*.7*sin(t),r*cos(t)) for t in (-1.217+j*.152125 for j in range(17))],"lamp",40)
    for s in (-1,1):
        m.cylinder(x,y,[(z+s*.66*r-.022,r*.365),(z+s*.66*r+.022,r*.36)],"brass")
    for j in range(12):
        a=j*tau/12
        m.tube([(x+(r+.003)*cos(a)*cos(t),y+(r+.003)*sin(a)*cos(t),z+r*.7*sin(t))
                for t in (-1.21+k*.242 for k in range(11))],.004,"bronze",5)
    m.strip((x,y,z-.66*r),(x,y,z-.93*r),.021,"brass")


def tea_deck(m,plaque):
    z=TEA
    stairs(m,15.84,-17.98,-5.60,z,2.04,17,1.50,True)
    plaque(m,17.574,-18.517,1.063,"茶廊  2F ↑",1.258,"lemon",height=.466)
    for u in (17.21,17.94):
        m.strip((u,-18.478,0),(u,-18.478,.945),.042,"brass")
    m.hit(17.574,-18.49,.624,1.2,.10,1.248)
    deck(m,14.79,17.068,-5.60,-2.475,z)
    deck(m,17.068,20.82,-17.24,-2.475,z)
    deck(m,2.54,20.82,-19.96,-17.24,z)
    for x,y,u,v in ((14.82,-5.60,14.82,-2.53),(14.82,-2.53,20.764,-2.53),
                    (16.86,-5.60,17.11,-5.60),(17.11,-5.60,17.11,-17.292),
                    (2.603,-17.292,17.11,-17.292),(2.603,-17.292,2.603,-19.893)):
        balustrade(m,(x,y,z),(u,v),wood=True)
    # Bookend the stair with a reading loggia overlooking the juice bar.
    m.b(20.749,-11.205,z+1.66,.123,17.42,3.32,"walnut",True)
    m.b(11.68,-19.896,z+1.66,18.28,.105,3.32,"sea",True)
    m.b(11.68,-18.57,z+3.31,18.40,2.92,.165,"cedar")
    m.b(15.899,-4.016,z+3.31,2.42,3.213,.165,"cedar")
    m.strip((2.65,-17.272,z-.309),(20.73,-17.272,z-.309),.033,"lamp")
    for j in range(7):
        x=3.899+2.59*j
        m.b(x,-19.817,z+1.758,2.345,.034,2.569,"paper")
        m.b(x,-19.721,z+.491,2.45,.23,.115,"oak")
        for i in range(15):
            m.b(x+.16*(i-7),-19.762,z+1.758,.033,.095,2.571,"cedar")
        for k in range(12):
            m.b(x,-19.737,z+.538+.222*k,2.343,.069,.031,"oak")
        m.b(x-1.293,-19.742,z+1.624,.154,.213,3.25,"walnut")
        m.b(x-1.293,-18.577,z+3.106,.161,2.758,.24,"walnut")
        paper_lamp(m,x,-18.47,z+2.654,z+3.253)
        if j<5:
            m.b(x,-19.235,z+.184,2.12,.68,.368,"walnut",True,.033)
            m.b(x,-19.234,z+.416,2.13,.68,.122,"mossstone",False,.052)
            m.b(x,-19.479,z+.647,2.13,.166,.523,"linen",False,.072)
            for s in (-1,1):
                m.b(x+s*.946,-19.237,z+.463,.105,.674,.258,"oak",False,.037)
            for i in range(4):
                m.b(x-.67,-19.12,z+.492+.028*i,.262,.188,.028,"indigo" if i%2 else "paper",False,.005,i*.06)
    paper_lamp(m,15.91,-3.98,z+2.667,z+3.24,.446)
    for x in (3.772,8.98,14.21):
        m.pot(x,-17.375,z,.183)
        m.hit(x,-17.375,z+.192,.34,.34,.383)


def sky_stair(m,plaque):
    z=SKY
    stairs(m,-3.68,4.555,16.055,z,1.49,16,1.42,False)
    plaque(m,-4.48,4.448,1.202,"温室 ↑",.868,"aqua",height=.392)
    m.strip((-4.48,4.481,0),(-4.48,4.481,1.074),.043,"brass")
    m.hit(-4.48,4.465,.70,.843,.10,1.4)
    deck(m,CX+.88,-2.935,JUNCTION-.88,JUNCTION+.88,z)
    for a,b in (((CX+.88,JUNCTION-.88),(-4.425,JUNCTION-.88)),
                ((CX+.88,JUNCTION+.88),(-2.935,JUNCTION+.88)),((-2.935,JUNCTION-.88),(-2.935,JUNCTION+.88))):
        balustrade(m,(*a,z),b)
    for s in (-1,1):
        m.strip((CX+.878,JUNCTION+s*.851,z-.279),(-2.946,JUNCTION+s*.851,z-.279),.044,"lamp")
        v=JUNCTION+s*.824
        m.strip((-5.99,v,z-.22),(-5.99,v,9.928),.037,"bronze")
        m.cylinder(-5.99,v,[(z+.986,.051),(z+1.129,.076),(z+1.276,.071),(z+1.356,.042)],"brass")

def teapot(m,x,y,z,finish):
    m.cylinder(x,y,[(z+h,r) for h,r in [(0,.072),(.019,.084),(.062,.114),(.115,.122),(.158,.096),
                                          (.177,.067),(.189,.076),(.203,.049),(.211,.018)]],finish,40)
    m.hoop(x,y,z+.18,.073,.005,"brass")
    m.sphere(x,y,z+.222,.022,"brass",.75)
    m.rod((x,y-.081,z+.073),(x,y-.165,z+.136),.042,finish,16,.023)
    m.rod((x,y-.165,z+.136),(x,y-.189,z+.197),.023,finish,16,.017)
    m.hoop(x,y-.189,z+.196,.017,.003,"brass",segments=18)
    m.tube([(x+.133*cos(t),y,z+.092+.266*sin(t)) for t in (pi*i/24 for i in range(25))],.009,"bronze",8)
    for s in (-1,1):
        m.strip((x+s*.091,y,z+.099),(x+s*.14,y,z+.099),.017,"brass")


def tea_setting(m,y):
    from GinkgoCraft import pillow
    z=TEA
    # Channel-tufted upholstery and an unfastened cushion with a sewn welt.
    m.b(20.24,y,z+.196,.854,2.36,.375,"walnut",True,.048)
    m.b(20.23,y,z+.427,.85,2.326,.171,"ivy",False,.067)
    for j in range(12):
        m.b(20.565,y+(j-5.5)*.195,z+.79,.224,.197,.684,"ivy",False,.081)
    pillow(m,(20.324,y+.704,z+.758),(.484,.467),.116,"cotton",True,pi-.16)
    x=19.501
    for s in (-1,1):
        m.b(20.242,y+1.136*s,z+.446,.894,.133,.392,"oak",False,.057)
    m.cylinder(x,y,[(z,.284),(z+.056,.269),(z+.097,.102),(z+.673,.071),(z+.706,.317)],"bronze",40)
    m.cylinder(x,y,[(z+.676,.516),(z+.746,.523),(z+.789,.559),(z+.804,.547)],"walnut",80)
    for h,r in ((.691,.519),(.779,.551)):
        m.hoop(x,y,z+h,r,.009,"brass",segments=72)
    m.hit(x,y,z+.402,.921,.953,.805)
    m.chair(18.904,y-.077,z,-1)
    m.b(18.908,y-.077,z+.505,.416,.433,.075,"ivy",False,.038)
    # Draining tray, gaiwans and a handle arch above the iron kettle.
    m.b(x-.068,y-.056,z+.816,.618,.491,.03,"walnut",False,.01)
    for i in range(13):
        m.b(x-.069,y-.268+i*.035,z+.841,.58,.029,.019,"cedar")
    teapot(m,x+.015,y-.078,z+.851,"ink")
    for i in (-1,0,1):
        u,v=x-.248,y-.059+i*.144
        m.cylinder(u,v,[(z+.851,.038),(z+.861,.035),(z+.908,.062),(z+.914,.061),(z+.905,.054)],"porcelain")
        m.cylinder(u,v,[(z+.9,.053),(z+.906,.054)],"copper",20)
        m.hoop(u,v,z+.91,.061,.002,"brass",segments=24)
    m.cylinder(x+.076,y+.318,[(z+.804,.094),(z+.857,.164),(z+.865,.16),(z+.837,.079)],"jade")
    for i in range(3):
        m.sphere(x+.076+.074*cos(2.09*i),y+.318+.074*sin(2.09*i),z+.895,.063,"saffron",.92)
    for j in range(3):
        m.b(x+.324,y-.1,z+.816+.023*j,.155,.247,.024,("sea","paper","sea")[j],False,.004,.19)
    m.b(x+.324,y-.1,z+.877,.178,.016,.006,"brass",False,0,.19)


def tea_room(plaque):
    m=Model(467)
    b=m.b
    z=TEA
    b(18.917,-9.864,z+3.344,3.985,14.79,.229,"oak")
    for j in range(4):
        b(17.241+j*1.074,-9.862,z+3.183,.095,14.75,.117,"cedar")
    for j in range(7):
        y=-17.24+j*2.45
        b(18.926,y,z+3.075,3.978,.172,.248,"walnut")
        for x,s in ((17.151,1),(20.581,-1)):
            b(x,y,z+1.54,.155,.196,3.08,"cedar",True,.018)
            m.beam((x,y,z+2.542),(x+s*.526,y,z+3.055),.118,.117,"oak",.008)
            for h in (.134,2.51,3.018):
                b(x,y,z+h,.192,.224,.122,"bronze")
                for dy in (-.07,.07):
                    m.strip((x+s*.093,y+dy,z+h),(x+s*.113,y+dy,z+h),.019,"brass")
        if j==6:break
        paper_lamp(m,18.134,y+1.22,z+2.687,z+3.31,.388)
        # Sliding lattice shutters leave an open vista between the folded leaves.
        if j<5:
            v=y+.423
            b(17.173,v,z+.372,.087,.672,.744,"oak",True)
            for k in range(7):
                b(17.173,v+(k-3)*.101,z+1.85,.069,.028,2.243,"walnut")
            for k in range(18):
                b(17.184,v,z+.781+k*.123,.046,.653,.023,"cedar")
            b(17.171,v,z+2.842,.098,.699,.16,"oak")
            m.pot(17.306,v+.029,z,.17)
            m.hit(17.293,v,z+.239,.334,.338,.478)
        # Silk backing, narrow stiles and brass inlay.
        b(20.645,y+1.223,z+1.833,.05,2.33,1.891,"paper")
        for k in range(15):
            b(20.594,y+.127+k*.157,z+1.894,.046,.038,1.894,"oak")
        for k in range(10):
            b(20.582,y+1.22,z+1.059+k*.193,.053,2.333,.033,"walnut")
        b(20.481,y+1.221,z+1.144,.336,2.373,.071,"oak")
    for y in (-16.011,-13.567,-6.216,-3.766):
        tea_setting(m,y)
        m.pot(20.47,y-.889,z+1.184,.117)
    # Custom tea collection between the two pairs of tables.
    for j in range(4):
        y=-11.736+j*1.204
        b(20.197,y,z+.487,.868,1.197,.974,"walnut",True,.029)
        b(20.13,y,z+.992,1.088,1.206,.095,"oak",False,.016)
        b(19.594,y,z+.928,.049,1.201,.026,"lamp")
        for k in (-1,1):
            v=y+k*.299
            b(19.756,v,z+.484,.049,.566,.692,"cedar")
            b(19.729,v,z+.481,.027,.462,.578,"sea")
            m.strip((19.708,v-.181*k,z+.651),(19.677,v-.181*k,z+.651),.025,"brass")
        b(20.526,y,z+1.982,.116,1.207,1.88,"walnut")
        for h in (1.48,1.912,2.344,2.773):
            b(20.239,y,z+h,.502,1.207,.046,"cedar")
            b(20.062,y,z+h-.035,.033,1.162,.018,"lamp")
        for row in range(3):
            for col in range(4):
                v=y+(col-1.5)*.291
                h=z+1.504+row*.432
                finish=("porcelain","jade","brass","sea")[(row+j)%4]
                m.cylinder(20.207,v,[(h+dh,r) for dh,r in ((0,.082),(.02,.101),(.08,.114),(.209,.109),(.245,.077),(.267,.077))],finish,28)
                m.cylinder(20.207,v,[(h+.256,.084),(h+.286,.089),(h+.297,.068),(h+.302,.026),(h+.326,.026)],"brass",24)
                b(20.095,v,h+.133,.007,.084,.114,"paper")
                b(20.09,v,h+.133,.005,.016,.078,"wine")
        if j==1:m.pot(19.949,y,z+1.042,.155)
        else:
            teapot(m,19.936,y,z+1.041,("copper" if j%2 else "sea"))
            for k in (-1,1):m.cup(19.839,y+.303*k,z+1.042,.062)
    plaque(m,15.92,-2.598,z+2.441,"果庭  ·  茶廊",2.13,"lemon",height=.485)
    for x in (15.32,16.52):
        m.strip((x,-2.598,z+2.632),(x,-2.598,z+3.26),.023,"brass")
    return m

def propagation(m,x,y,z):
    """Potting bench, cultivation light, seed trays and small hand mister."""
    for s in (-1,1):
        v=y+s*.736
        for u in (x-.267,x+.269):
            m.strip((u,v,z),(u,v,z+(.901 if u<x else 1.748)),.029,"bronze")
        m.tube([(x+.269,v,z+1.741),(x+.184,v,z+1.819),(x-.12,v,z+1.819)],.027)
    m.hit(x,y,z+.454,.646,1.62,.908)
    for h in (.193,.894):
        m.b(x,y,z+h,.672,1.622,.061,"oak",False,.018)
        m.b(x-.334,y,z+h,.017,1.608,.029,"brass")
    m.b(x+.178,y,z+1.324,.32,1.57,.046,"cedar")
    m.b(x-.12,y,z+1.798,.173,1.562,.095,"brass",False,.041)
    m.b(x-.12,y,z+1.738,.114,1.487,.028,"lamp")
    for k in range(7):
        v=y+(k-3)*.208
        m.pot(x+.135,v,z+1.348,.075)
        for i in range(3):
            h=z+.224+i*.066
            m.cylinder(x-.122,v,[(h,.062),(h+.116,.088),(h+.122,.093),(h+.147,.093),(h+.148,.078),(h+.092,.071)],"clay",20)
        if k%2:
            m.pot(x+.117,v,z+.224,.088)
    for k in range(2):
        u,v=x-.142,y-.549+k*.994
        m.cylinder(u,v,[(z+.927,.104),(z+.938,.112),(z+.956,.109),(z+1.105,.097),(z+1.137,.031),
                        (z+1.198,.028),(z+1.214,.04)],"brass")
        m.strip((u,v,z+1.212),(u,v,z+1.277),.012,"bronze")
        m.strip((u,v,z+1.268),(u,v,z+1.287),.041)
        m.tube([(u,v,z+1.179),(u-.077,v,z+1.218),(u-.108,v,z+1.193)],.014)
    m.pot(x-.036,y,z+.924,.176)
    m.hoop(x-.036,y,z+.944,.19,.017,"brass")
    for k in range(6):
        a=tau*k/6
        m.tube([(x-.036+.19*cos(a)*cos(t),y+.19*sin(a)*cos(t),z+.968+.535*sin(t))
                for t in (j*pi/18 for j in range(10))],.007,"brass",6)
    m.sphere(x-.036,y,z+1.524,.043,"brass")


def greenhouse(m,index,arc):
    x,y,z=CX,BAYS[index],SKY
    r=RADIUS
    # Steps in the collision footprint are buried in the curved planters.
    m.cylinder(x,y,[(z-.41,1.108),(z-.341,1.976),(z-.21,2.31),(z-.073,r)],"sea",96)
    m.cylinder(x,y,[(z-.078,r),(z,r)],"planks",96)
    for j in range(-7,8):
        u=2*r*j/15
        m.hit(x+u,y,z-.143,2*r/15,2*sqrt(r*r-u*u),.286)
    for width,h,mat,th in ((1.907,-.35,"lamp",.049),(2.304,-.211,"brass",.034),(2.35,-.067,"bronze",.046),
                           (r,2.424,"brass",.048),(.576,3.611,"brass",.074),(.51,3.631,"bronze",.032)):
        m.hoop(x,y,z+h,width,th,mat,segments=96)
    # The spring line is above the open arches. Omit the corresponding panes
    # of the pressure glazing in StationCity so the player can actually enter.
    for j in range(24):
        a=j*pi/12
        u,v=cos(a),sin(a)
        def pt(d,h):
            return x+u*d,y+v*d,z+h
        door=(index>0 and 16<j<20) or (index<2 and 4<j<8)
        if not door:
            m.strip(pt(r,0),pt(r,2.44),.031,"bronze",10)
            m.strip(pt(r,.773),pt(r,.898),.048)
        m.tube([pt(r*cos(k*pi/28),2.424+1.225*sin(k*pi/28)) for k in range(13)],.028,"brass",8)
        m.strip(pt(.568,3.543),pt(.568,3.679),.021,"bronze",8)
        if j%6==3:
            m.strip(pt(1.667,3.278),pt(1.667,9.90-z),.048,"bronze")
            m.strip(pt(1.667,3.283),pt(1.667,3.536),.073,"brass")
    for k in (3,6,9):
        t=k*pi/28
        m.hoop(x,y,z+2.424+1.225*sin(t),r*cos(t),.018,"bronze",segments=96)
    for side in (-1,1):
        a=pi/2*side
        door=0<=index+side<3
        for h,w in ((.132,.042),(.896,.029),(1.547,.016)):
            m.hoop(x,y,z+h,r,w,"bronze",segments=32,start=a+(pi/6 if door else 0),sweep=pi/2-(pi/6 if door else 0))
            m.hoop(x,y,z+h,r,w,"bronze",segments=32,start=a-pi/2,sweep=pi/2-(pi/6 if door else 0))
        if door:
            for u in (-1,1):
                v=y+side*2.111
                m.strip((x+u*1.047,v,z),(x+u*1.047,v,z+1.795),.057,"brass",16)
                m.strip((x+u*.885,v,z+1.052),(x+u*1.057,v,z+1.052),.044,"bronze")
                m.sconce(x+u*1.235,v-side*.264,z+1.584,-u)
            for d,w in ((0,.058),(.092,.022)):
                m.tube([(x+(1.047+d)*cos(t),y+side*2.111,z+1.795+(.623+d)*sin(t))
                        for t in (k*pi/28 for k in range(29))],w,"brass",12)
    for side in (-1,1):
        if side>0 and index<2:
            propagation(m,x+1.612,y,z)
            continue
        a=pi if side<0 else 0
        for r0,r1,h,height,finish in ((1.299,2.291,.002,.105,"brass"),(1.326,2.277,.106,.382,"sea"),
                                     (1.302,2.312,.485,.057,"brass"),(1.36,2.269,.539,.023,"garden")):
            arc(m,x,y,r0,r1,z+h,height,a-.872,1.744,finish,42)
        # Porcelain tiles laid separately around each curved face, with reveals.
        for k in range(16):
            t=a-.871+k*.109
            for j in range(2):
                arc(m,x,y,1.315,1.33,z+.115+.186*j,.176,t,.105,"jade" if (k+3*j)%5==0 else "sea",3)
            if k%2==0:
                m.hit(x+1.817*cos(t+.109),y+1.817*sin(t+.109),z+.271,.875,.594,.548)
        for k in (-.562,.039,.476):
            u,v=x+1.359*cos(a+k),y+1.359*sin(a+k)
            m.strip((u,v,z+.524),(u,v,z+.84),.009,"brass")
            m.b(u,v,z+.811,.023,.188,.102,"paper",False,.006,k)
            for i in range(2):
                m.b(u-side*.014,v,z+.825-.025*i,.005,.111-.039*i,.008,"bronze",False,0,k)
        m.hoop(x,y,z+.221,1.267,.023,"copper",segments=34,start=a-.74,sweep=1.48)
        m.strip((x+side*1.267,y,z+.221),(x+side*1.169,y,z+.221),.026,"brass")
        m.hoop(x+side*1.162,y,z+.221,.089,.012,"brass",pi/2,24)
    # Floor drain, inset radial slots, service screws.
    m.cylinder(x,y,[(z,.214),(z+.011,.211)],"brass",48)
    m.hoop(x,y,z+.013,.189,.005,"bronze")
    for k in range(28):
        t=tau*k/28
        m.b(x+.119*cos(t),y+.119*sin(t),z+.013,.109,.017,.005,"ink",False,0,t)
    if index!=1:
        s=1 if index==2 else -1
        m.cylinder(x,y+s*1.725,[(z,.482),(z+.104,.526),(z+.549,.489),(z+.595,.558)],"ceramic",64)
        m.hoop(x,y+s*1.725,z+.585,.563,.033,"brass")
        m.hit(x,y+s*1.725,z+.297,1.061,1.032,.594)
        if index==2:
            # A curved slat seat around the flowering tree.
            arc(m,x,y,.836,1.249,z+.398,.073,.503,pi-1.006,"walnut",54)
            for r0,h in ((.861,.213),(1.201,.224),(1.241,.875)):
                m.hoop(x,y,z+h,r0,.027,"brass",segments=42,start=.52,sweep=pi-1.04)
            for j in range(27):
                t=.542+j*(pi-1.084)/26
                u,v=cos(t),sin(t)
                m.b(x+u*1.042,y+v*1.042,z+.483,.423,.076,.047,"oak",False,.009,t)
                m.b(x+u*1.24,y+v*1.24,z+.676,.061,.09,.417,"cedar",False,.011,t)
                if j%4==0:
                    m.hit(x+u*1.041,y+v*1.041,z+.389,.382,.376,.779)
                    m.strip((x+u*1.067,y+v*1.067,z),(x+u*1.067,y+v*1.067,z+.42),.027,"bronze")


def glasshouses(arc,plaque):
    m=Model(271)
    for j in range(3):
        greenhouse(m,j,arc)
    for i in range(2):
        start,end=BAYS[i]+2.108,BAYS[i+1]-2.108
        deck(m,CX-.88,CX+.88,start,end,SKY)
        for s in (-1,1):
            x=CX+s*.88
            if i==1 and s==1:
                for a,b in ((start,JUNCTION-.88),(JUNCTION+.88,end)):
                    balustrade(m,(x,a,SKY),(x,b))
            else:
                balustrade(m,(x,start,SKY),(x,end))
            m.strip((x,start,SKY-.28),(x,end,SKY-.28),.038,"lamp")
    plaque(m,CX-.876,JUNCTION,SKY+1.423,"育苗  ·  蕨园     玉兰",1.661,"aqua",1,"x",.337)
    return m
