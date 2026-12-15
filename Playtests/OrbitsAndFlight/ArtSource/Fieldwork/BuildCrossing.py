"""Platform 1. Passage dimensions match the existing passenger and guideway frames."""
from pathlib import Path
import sys,math
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *
begin('Crossing')
cream,red,iron,copper,glass,lit,rubber,nickel,weave,runner=('EnamelCream','TransitTeal','TractionIron',
    'DoorBrass','TransitGlazing','LampOpal','WindowGasket','AxlePolish','SaddleWeave','CabinLinoleum')
for name in palettes['Transit/Finishes']:
    slots[name]='/Game/Survey/Workshop/Profiles/MeridianExpress/MI_MeridianExpress_'+name
tints[red]=(.436,.052,.024)
granite,gold,peel='CastAggregate','CraneOchre','OxidePrimer'
slot('LowMarker','/Game/Survey/Fieldwork/M_LowMarker',(.076,.35,.294))
slot('ServiceDiffuser','/Game/Survey/Fieldwork/M_ServiceDiffuser',(1.,.73,.42))
def e(p):return (p[0],-p[1],p[2])
def b(label,pos,size,mat,r=0.):
    return box(label,e(pos),size,mat,min(r,.40*min(size)))
def t(label,a,c,r,mat,n=12):return pin(label,e(a),e(c),r,mat,n)
def spar(label,a,c,w,d,mat,r=0.):return beam(label,e(a),e(c),w,d,mat,r)
def hose(label,nodes,w,mat):return rail(label,[e(p) for p in nodes],w,mat,12)

# Outer, flush sliding leaves. The lower gasket clears the tilted link to the
# station by 14 mm even when the two leaves meet on the platform centreline.
part('SaloonLeaf')
for s in (-1.,1.):
    b('Extruded stile',(s*.465,0.,2.547),(.098,.072,2.166),cream,.015)
    b('Seal carrier',(s*.511,0.,2.548),(.012,.063,2.145),iron,.004)
    b('Soft leading edge',(s*.518,-.002,2.547),(.009,.055,2.143),rubber,.003)
    b('Passenger grab',(s*.454,-.053,2.372),(.026,.045,.58),copper,.012)
    for z in (2.087,2.657):
        b('Pull socket',(s*.454,-.039,z),(.068,.036,.074),nickel,.008)
    b('Paint turn at edge',(s*.46,.036,1.759),(.108,.006,.268),red,.002)
    b('Drive dog',(s*.325,0.,3.674),(.119,.045,.095),iron,.012)
    t('Hanger roller',(s*.325,.022,3.69),(s*.325,-.03,3.69),.047,nickel,18)
    t('Hanger axle',(s*.325,.03,3.69),(s*.325,-.04,3.69),.017,iron,10)
b('Inside return',(0,0.,1.835),(.857,.064,.742),cream,.018)
b('Inner skirting',(0,-.036,1.936),(.84,.024,.433),red,.017)
b('Skirting scuff pad',(0,-.037,1.59),(.82,.016,.206),nickel,.006)
b('Seal shoe',(0.,0.,1.451),(1.032,.076,.031),rubber,.009)
b('Body stripe return',(0,.034,1.759),(.839,.01,.268),red,.003)
b('Header panel',(0,0,3.574),(.86,.074,.114),cream,.011)
# Corners radiused through the full rebate, including the inside edge.
def window(w,h,rc):
    return [(x,z+2.86) for x,z in rounded(w,h,rc,6)]
for rw,rh,ro,d,mat,title in [(.862,1.354,.138,.033,iron,'Window rebate'),
        (.818,1.314,.115,.043,rubber,'Window lip')]:
    a=window(rw,rh,ro)
    inner=window(rw-.06,rh-.061,ro-.029)
    for k in range(len(a)):
        j=(k+1)%len(a)
        rows=[]
        for idx in (k,j):
            x,z=a[idx];xi,zi=inner[idx]
            rows.append([(x,-d,z),(xi,-d,zi),(xi,d,zi),(x,d,z)])
        shop.loft(title,rows,mat,0.)
# Square outer corner masked by the real seal. The glass also seats in the
# 21 mm gasket groove on either side of the pocket.
shop.loft('Drop light',[[(x,y,z) for x,z in window(.78,1.279,.094)] for y in (-.009,.009)],glass,0.)
for s in (-1.,1.):
    for k in (-1.,1.):
        # Radius infill at the ends of the otherwise square extrusion.
        outer=[]
        for i in range(7):
            a=i*pi/12.
            outer.append((s*(.293+.138*cos(a)),2.86+k*(.539+.138*sin(a))))
        outer.append((s*.431,2.86+k*.677))
        shop.loft('Die cast corner',[[(x,y,z) for x,z in outer] for y in (-.029,.029)],cream,0.)
b('Safety waist bar',(0,-.049,2.199),(.864,.035,.046),nickel,.009)
for i in (-1,1):
    b('Sill locator',(i*.354,-.054,2.172),(.081,.032,.024),'LowMarker',.007)
close()

part('SaloonTrack')
b('Door actuator shield',(0.,1.811,3.768),(4.469,.25,.155),cream,.028)
b('Drive channel',(0.,1.851,3.689),(4.413,.12,.082),iron,.016)
b('Wiper extrusion',(0.,1.94,3.711),(4.363,.035,.052),rubber,.012)
b('Polished rider',(0.,1.934,3.738),(4.364,.034,.017),nickel,.006)
b('Covered motor',(0.,1.935,3.785),(.854,.095,.077),red,.011)
b('Canopy courtesy light',(0.,1.889,3.633),(1.855,.055,.022),'ServiceDiffuser',.007)
for sign in (-1.,1.):
    b('End return',(sign*2.207,1.843,3.706),(.073,.232,.134),iron,.014)
    b('Door guide',(sign*1.635,1.790,1.455),(1.231,.123,.067),nickel,.018)
    b('Threshold brush',(sign*1.620,1.77,1.501),(1.204,.028,.031),rubber,.009)
    for j in (-.219,0.,.219):
        b('Sliding rail pad',(sign*(1.49+j),1.723,1.445),(.117,.153,.12),iron,.012)
    b('Latch contact',(sign*1.132,1.774,2.934),(.102,.027,.64),nickel,.008)
    t('Slow close buffer',(sign*2.194,1.839,3.679),(sign*2.13,1.839,3.679),.033,rubber)
close()

part('VestibuleCeiling')
for i in range(11):
    x=(i-5)*1.397
    b('Perforated ceiling return',(x,0,3.799),(1.373,1.274,.036),cream,.012)
    if i<10:b('Removable ceiling runner',(x+.697,0.,3.804),(.031,1.274,.041),iron,.007)
for side in (-1.,1.):
    for i in range(4):
        x=(i-1.5)*3.827
        b('Vent grille',(x,.66*side,3.784),(3.814,.098,.08),iron,.01)
        for offset in (-.031,.015):
            b('Vent vane',(x,(.665+offset)*side,3.744),(3.791,.017,.021),nickel,.005)
        b('Side lamp recess',(x,side*.773,3.77),(3.818,.13,.07),rubber,.021)
        b('Diffuser',(x,side*.768,3.733),(3.678,.087,.027),'ServiceDiffuser',.012)
        for dx in (-1.08,0.,1.08):
            b('Light clamp',(x+dx,side*.772,3.74),(.046,.119,.062),nickel,.006)
    for x in (-7.48,-2.5,2.5,7.48):
        # Connect the rack to the passenger frame without entering the aisle.
        b('Door head return',(x,1.37*side,3.593),(.168,.159,.439),cream,.024)
        b('Long grip shoe',(x,1.352*side,2.23),(.163,.111,.126),iron,.014)
        t('Rubber spacer',(x,1.352*side,2.20),(x,1.352*side,2.266),.071,rubber,14)
        hose('Continuous handrail',[(x,1.35*side,2.257),(x,1.292*side,2.309),
              (x,1.282*side,2.39),(x,1.282*side,3.111),(x,1.30*side,3.167),(x,1.38*side,3.202)],.019,copper)
        b('Grab head bolt',(x,1.34*side,3.204),(.142,.107,.085),nickel,.016)
for side in (-1.,1.):
    b('Inside pelmet',(side*.644,1.405,3.611),(1.275,.213,.129),cream,.028)
    b('Pelmet seat',(side*.644,1.398,3.556),(1.26,.212,.046),iron,.015)
    b('Threshold practical',(side*.544,1.384,3.525),(.91,.137,.029),'ServiceDiffuser',.009)
close()

part('ConcourseSteps')
# Nine existing concrete risers. All elevations in the station ground frame.
for k in range(9):
    y,level=5.05-.37*k,.25+.196*(k+1)
    b('Folded stair pan',(0.,y-.06,level+.0125),(1.963,.265,.025),iron,.005)
    b('High friction nose',(0.,y+.135,level+.010),(1.83,.045,.018),gold,.004)
    for offset in (-.131,-.073,-.015,.043):
        b('Tread grip',(0.,y+offset,level+.026),(1.73,.035,.004),rubber,.0015)
    b('Concealed riser angle',(0.,y+.194,level-.102),(1.96,.018,.115),nickel,.004)
    b('Inset riser',(0.,y+.205,level-.101),(1.81,.011,.085),iron,.004)
    for s in (-1.,1.):
        b('Kick return',(s*.946,y+.016,level-.072),(.058,.36,.158),iron,.009)
        b('Step clip',(s*.912,y+.028,level+.019),(.106,.044,.022),nickel,.007)
        if k%4==0:
            b('Cast rail shoe',(s*.93,y,level+.05),(.146,.146,.106),nickel,.014)
            b('Rail collar',(s*.93,y,level+.104),(.113,.112,.04),rubber,.008)
            t('Post',(s*.93,y,level+.09),(s*.93,y,level+.853),.029,iron,12)
            t('Cradle',(s*.93,y,level+.802),(s*.93,y,level+.89),.037,nickel)
            for offset in (-.051,.051):
                t('Anchor stud',(s*.93+offset,y+.041,level+.10),(s*.93+offset,y+.041,level+.111),.011,iron,6)
        if k in (1,4,7):b('Task window',(s*.816,y+.213,level-.091),(.088,.008,.031),'ServiceDiffuser',.003)
for s in (-1,1):
    x=s*.93
    hose('Returned stair rail',[(x,5.22,1.067),(x,5.22,1.216),(x,5.196,1.266),(x,5.116,1.314),
          (x,2.097,2.888),(x,2.039,2.90),(x,2.001,2.874),(x,1.986,2.822),(x,2.031,2.601)],.032,copper)
    spar('Low rail',(x,5.05,.917),(x,2.09,2.464),.037,.043,iron,.007)
    spar('Continuous stringer',(x,5.125,.292),(x,1.97,1.961),.107,.123,iron,.012)
    b('Toe plate',(x,5.18,.275),(.218,.36,.045),nickel,.008)
A=Vector((0,1.55,1.84))
B=Vector((0,2.11,2.035))
up=Vector((0.,-(B-A).z,(B-A).y)).normalized()
spar('Passenger bridge',A-up*.020,B-up*.020,1.82,.04,nickel,.005)
for j in range(10):
    p=A.lerp(B,(j+.38)/10.)+up*.003
    b('Bridge grip',p,(1.705,.018,.007),rubber,.002)
for s in (-1.,1.):
    p=B+Vector((s*.86,0.,-.031))
    t('Bridge pivot',p-Vector((.053,0.,0.)),p+Vector((.053,0.,0.)),.041,iron,14)
    b('Edge cap',(s*.901,2.17,2.022),(.072,.132,.052),copper,.013)
# Flared enamel markers return at the first stair. Wheel bags and boots
# leave the centre of the head landing clear.
for s in (-1.,1.):
    b('Jamb clearance border',(s*1.204,4.08,.254),(.054,2.897,.008),gold,.002)
    b('Stair end bar',(s*.982,5.52,.255),(.473,.054,.009),gold,.002)
    for i in range(4):
        b('Recessed warning strip',(s*(.15+i*.22),5.53,.257),(.173,.043,.014),nickel,.004)
close()

part('PlatformEdge')
# Six metre module, aligned with the truss centres. The public edge line sits
# on the original amber band query surface.
b('Safety strip base',(0.,3.40,.266),(5.997,.327,.034),iron,.006)
for j in range(6):
    x=-2.5+j
    b('Fluted sand cast insert',(x,3.40,.287),(.973,.311,.01),gold,.003)
    for dy in (-.043,.043):
        b('Inlaid edge wear',(x,3.4+dy,.291),(.901,.014,.006),peel,.002)
    b('Wear shoe',(x-.456,3.4,.285),(.057,.318,.014),nickel,.003)
for j in range(10):
    x=-2.7+.60*j
    b('Drain lip',(x,2.665,.248),(.598,.115,.016),iron,.003)
    for k in range(8):b('Drain inlet',(x-.245+.07*k,2.664,.256),(.016,.081,.007),rubber,.002)
b('Back lap',(0.,11.19,.253),(5.985,.17,.011),nickel,.003)
b('Set joint',(0.,8.85,.251),(5.99,.018,.003),rubber,0)
for k in (0,1):b('Bedding joint',(-2.98+3.*k,7.07,.251),(.019,7.76,.003),rubber,0)
close()

part('ExpressBaggage')
b('Survey bag',(0.,0.,.106),(.508,.265,.193),weave,.052)
b('Reinforced base',(0.,0.,.026),(.514,.277,.049),rubber,.018)
b('Zip channel',(0.,0.,.149),(.508,.269,.018),iron,.005)
for s in (-1,1):
    b('Doubled webbing',(s*.143,0.,.113),(.031,.276,.192),peel,.009)
    for edge in (-1,1):
        b('Buckle',(s*.143,edge*.142,.125),(.052,.013,.031),nickel,.004)
        t('Fastener',(s*.142,edge*.141,.138),(s*.142,edge*.16,.138),.007,copper,8)
    b('Strap loop',(s*.143,0.,.199),(.037,.241,.031),iron,.009)
hose('Handle',[(-.142,0.,.192),(-.125,.013,.223),(-.076,.025,.246),(.089,.022,.244),(.132,0.,.219),(.14,0.,.19)],.012,rubber)
b('Seal',(0.,-.141,.08),(.093,.009,.049),cream,.003)
b('Closure witness',(0.,-.149,.08),(.018,.007,.036),gold,.002)
close()

# A sill used by both stops. A swaged curb, baseplates and expansion joint
# meet the platform behind the tail of each ramp.
part("StepLanding")
for s in (-1,1):
    b('Rubber rain mat',(s*1.458,6.041,.254),(1.198,.98,.012),runner,.004)
    for j in range(7):
        b('Stone rib',(s*1.46,5.669+j*.126,.261),(1.191,.053,.005),granite,.002)
    b('Apron seam',(s*2.622,7.11,.252),(.016,7.4,.004),rubber,.001)
    b('Rail side coping',(s*1.93,3.4,.267),(1.604,.31,.035),iron,.005)
    b('Short tactile',(s*1.935,3.4,.286),(1.576,.303,.018),gold,.004)
    for j in range(7):
        b('Short wear shoe',(s*(1.244+j*.235),3.4,.295),(.021,.268,.005),nickel,.002)
close()

finish()
