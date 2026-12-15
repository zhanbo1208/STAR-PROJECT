"""The working end of a survey stand. Receivers use the trolley's 184 mm sleeve pattern.
The terminal's existing collision and doors stay in place behind the pressure shutters.
"""
from pathlib import Path
import sys,math
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *
begin('StandWorks')
cream,teal,iron,gold='ServiceIvory','GalleryTeal','MillSteel','CraneOchre'
nickel,sill,orange,grip='BrushedNickel','CastAggregate','OxidePrimer','WindowGasket'
lamp,glass,marker='ServiceDiffuser','ServiceWindow','LowMarker'
for key,tint in [(lamp,(1.,.73,.42)),(glass,(.047,.102,.136)),(marker,(.076,.35,.294))]:
    slot(key,'/Game/Survey/Fieldwork/M_'+key,tint)

def b(label,pos,size,mat,r=0.):
    x,y,z=pos
    return box(label,(x,-y,z),size,mat,min(r,.42*min(size)))
def e(p):return (p[0],-p[1],p[2])
def t(label,a,c,r,mat,n=12):return pin(label,e(a),e(c),r,mat,n)
def spar(label,a,c,w,d,mat,r=0.):return beam(label,e(a),e(c),w,d,mat,r)
def hose(label,nodes,w,mat):return rail(label,[e(p) for p in nodes],w,mat,10)

def sleeve(x,y,z):
    t('Return sleeve',(x-.318,y,z),(x+.316,y,z),.092,cream,24)
    for i in (-.299,-.199,.251,.30):
        t('Double seal collar',(x+i-.016,y,z),(x+i+.016,y,z),.103,teal,20)
    for i in (-.318,.318):
        t('Threaded closure',(x+i-.01,y,z),(x+i+.01,y,z),.082,nickel,20)
    t('Index ring',(x+.086,y,z),(x+.109,y,z),.095,gold,20)

# The operator stands at (0,-.842), facing +Y. The retained sorting pose
# reaches the scale at 84 to 95 cm. The vehicle approach remains open.
part('CoreReceiver')
for x in (-2.32,-.91,.89,2.16):
    for y in (-.367,.37):
        b('Levelling pad',(x,y,.027),(.24,.23,.054),iron,.013)
        b('Leg',(x,y,.442),(.085,.073,.802),teal,.011)
    b('Tie rail',(x,0.,.181),(.081,.842,.068),iron,.008)
for y in (-.403,.397):
    b('Extruded bed',(0.,y,.74),(4.862,.081,.148),teal,.014)
b('Return frame',(-.152,0.,.218),(4.568,.711,.055),iron,.011)
b('Rounded worktop',(-.497,0.,.805),(3.94,.983,.054),cream,.018)
b('Scale plinth',(0.,-.273,.847),(.568,.396,.032),nickel,.011)
b('Replaceable mat',(0.,-.277,.866),(.492,.358,.008),grip,.003)
b('Index light',(.264,-.351,.854),(.011,.139,.014),marker,.002)
for i in range(7):
    x=1.55+i*.144
    t('Return conveyor',(x,-.403,.777),(x,.402,.777),.062,nickel,16)
    t('Bearing boss',(x,-.47,.777),(x,-.415,.777),.03,iron,12)
for j,x in enumerate((-1.956,-1.101,.851)):
    for y in (-.241,0.,.241):
        for dx in (-.207,.165):b('Rubber cradle',(x+dx,y,.864),(.076,.214,.067),grip,.014)
        if j==1 and y<.1:continue
        if j==2 and y>0:continue
        sleeve(x,y,.986)
for i in range(3):
    x=-1.94+i*.88
    b('Caddy',(x,0.,.417),(.79,.627,.318),teal if i!=2 else orange,.029)
    b('Caddy lid',(x,0.,.603),(.817,.661,.086),cream,.021)
    b('Rim',(x,0.,.559),(.802,.643,.019),grip,.006)
    b('Carry handle pocket',(x,-.324,.447),(.271,.032,.073),iron,.012)
    t('Folded grip',(x-.111,-.345,.451),(x+.111,-.345,.451),.019,nickel,12)
for s in (-1.,1.):
    b('Canopy shoe',(s*2.43,.53,.094),(.415,.387,.188),sill,.026)
    spar('Raked canopy post',(s*2.43,.53,.17),(s*2.43,.741,3.35),.115,.158,teal,.011)
    spar('Canopy knee',(s*2.43,.667,2.187),(s*2.43,-.621,3.065),.071,.103,nickel,.007)
    spar('Overhead tie',(s*2.43,1.19,3.357),(s*2.43,-1.59,2.95),.165,.14,iron,.012)
for j in range(7):
    x=-2.31+.77*j
    spar('Folded roof plate',(x,1.19,3.48),(x,-1.62,3.07),.761,.09,cream if j not in (1,5) else gold,.017)
    spar('Standing seam',(x-.369,1.17,3.547),(x-.369,-1.61,3.142),.049,.116,teal,.009)
b('Gutter',(0.,-1.602,3.026),(5.516,.137,.202),teal,.027)
b('Survey light',(0.,-.46,3.021),(4.61,.226,.128),iron,.026)
for i in (-1,1):
    b('Opal guide',(i*1.128,-.46,2.949),(2.1,.176,.039),lamp,.012)
    b('Ceiling hanger',(i*1.973,-.46,3.139),(.046,.106,.185),nickel,.007)
hose('Canopy conduit',[(-2.418,.523,.085),(-2.417,.60,2.01),(-2.417,.613,2.76),(-2.326,.571,3.001),(-2.287,-.46,3.026)],.033,iron)
# Drop transfer from the 2.61 m lift rollers, aligned to their axis.
x0=3.236
b('Roller bed foundation',(x0,.301,.094),(1.559,2.21,.188),iron,.037)
for s in (-1.,1.):
    y=.301+s*.802
    for sign in (-1.,1.):
        spar('Scissor pantograph',(x0-sign*.61,y+sign*.055,.225),(x0+sign*.61,y+sign*.055,2.074),.078,.127,gold,.016)
    for z,dx in ((.251,-.59),(.251,.59),(1.15,0.),(2.06,-.59),(2.06,.59)):
        t('Pin',(x0+dx,y-.139,z),(x0+dx,y+.139,z),.096,teal,16)
    b('Roller channel',(x0,y,2.155),(1.58,.1,.212),teal,.022)
for j in range(8):
    x=x0-.666+j*.19
    t('Receiving roller',(x,-.469,2.202),(x,1.074,2.202),.078,nickel,16)
    t('Socket',(x,-.577,2.202),(x,-.527,2.202),.031,iron,10)
# Steel hand-off tongue, 30 mm below the rollers, leaving the load on the roller crowns.
b('Transfer tongue',(4.041,.301,2.246),(.268,1.449,.033),nickel,.006)
for y in (-.413,1.018):
    t('Transfer pin',(3.98,y,2.231),(4.095,y,2.231),.029,iron,12)
b('Upper landing',(x0,.31,2.069),(1.57,1.699,.122),iron,.014)
hose('Flexible hydraulic line',[(2.61,-.41,.18),(2.72,-.489,.25),(2.845,-.553,.85),(2.943,-.63,1.15),(3.432,-.61,1.737),(3.402,-.55,2.07)],.021,grip)
close()

# On the original centre mullion line at X=30.9. Shutters are closed at the
# existing terminal threshold, with a cantilever over the boarding pavement.
part('TerminalVestibule')
for i in (-1,1):
    y=2.854*i
    b('Threshold shoe',(-.319,y,.232),(.572,.552,.464),sill,.048)
    spar('Portal spine',(-.233,y,.325),(-.396,y,3.921),.275,.33,teal,.026)
    spar('Canopy strut',(-.337,y,2.683),(-2.437,y,3.562),.102,.124,nickel,.014)
    spar('Outrigger',(-.268,y,3.891),(-2.94,y,3.519),.178,.219,iron,.023)
    b('Returns',(-.393,2.371*i,1.673),(.146,.811,3.174),cream,.025)
    b('Gasket',(-.493,2.347*i,1.774),(.084,.645,2.307),grip,.015)
    b('Narrow light',(-.546,2.347*i,1.774),(.047,.574,2.209),glass,.016)
    b('Pressure flap',(-.426,.916*i,1.493),(.168,1.806,2.927),teal,.035)
    b('Floating seal',(-.521,.916*i,1.723),(.058,1.565,2.156),grip,.021)
    b('Glazing',(-.553,.916*i,1.718),(.028,1.486,2.069),glass,.007)
    b('Skirt',(-.543,.916*i,.326),(.081,1.61,.469),cream,.035)
    for z in (.126,.227,.321):
        b('Wear strip',(-.59,.916*i,z),(.024,1.315,.051),nickel,.005)
    b('Closing edge',(-.559,.069*i,1.488),(.057,.083,2.92),iron,.01)
    for z in (.85,1.379):
        t('Pull stub',(-.592,.24*i,z),(-.699,.24*i,z),.033,nickel)
    t('Round pull',(-.698,.24*i,.811),(-.698,.24*i,1.421),.028,gold,16)
    b('Sidelight jamb',(-.525,1.894*i,1.592),(.207,.122,3.165),nickel,.019)
    b('Impact guard',(-.638,1.893*i,1.457),(.063,.123,.334),gold,.017)
    for z in (1.297,1.337):b('Continuous witness',(-.582,1.006*i,z),(.009,1.523,.015),cream)
    for dy in (-.55,0.,.55):
        b('Drained mat',(-1.298,.957*i+dy,.018),(1.107,.549,.035),grip,.006)
        for j in range(14):
            b('Brush',(-.799-j*.077,.957*i+dy,.038),(.022,.542,.007),nickel)
b('Door sill',(-.444,0.,.035),(.603,4.105,.07),nickel,.012)
b('Top runner',(-.392,0.,3.128),(.553,5.38,.346),iron,.034)
b('Runner skirt',(-.673,0.,3.097),(.079,5.327,.281),cream,.016)
b('Inset guide',(-.736,0.,3.092),(.053,3.533,.041),marker,.006)
for j in range(-3,4):
    y=j*.928
    spar('Roof panel',(-.127,y,4.044),(-3.18,y,3.626),.919,.124,cream if abs(j)<3 else gold,.016)
    spar('Lap profile',(-.144,y+.434,4.099),(-3.161,y+.434,3.681),.05,.128,teal,.007)
b('Canopy nose',(-3.156,0.,3.536),(.156,6.59,.363),teal,.031)
for y in (-1.24,1.24):
    b('Overdoor lighting',(-1.738,y,3.703),(.305,2.372,.159),iron,.023)
    b('Louvre edge',(-1.739,y,3.61),(.243,2.221,.042),lamp,.009)
    for j in range(-6,7):
        b('Baffle',(-1.739,y+.164*j,3.61),(.284,.019,.081),teal,.004)
for y in (-3.74,3.74):
    b('Cart bollard base',(-1.973,y,.057),(.362,.362,.114),sill,.027)
    t('Cart bollard',(-1.973,y,.086),(-1.973,y,.986),.081,iron,14)
    t('Reflective collar',(-1.973,y,.692),(-1.973,y,.836),.09,gold,16)
    t('End cap',(-1.973,y,.958),(-1.973,y,1.006),.085,nickel,16)
close()

# The workshop's side-pocketed doors travel clear of a 104 m wide central opening.
part('HangarGuide')
b('Foundation kerb',(0.,-34.87,-2.129),(127.89,1.596,4.251),sill,.026)
for i in range(-8,9):
    b('Toe rib',(i*7.73,-35.671,-1.181),(.351,.247,2.35),iron,.021)
for i in range(-6,7):
    x=7.612*i
    b('Dock cushion',(x,-35.713,-.339),(2.59,.193,.471),grip,.057)
    for s in (-1.,1.):b('Buffer clamp',(x+s*.92,-35.819,-.332),(.126,.084,.418),gold,.016)

for s in (-1.,1.):
    for j in range(3):
        y=-33.96+.41*j
        x=s*(61.-1.18*j)
        b('Lower track',(s*57.87,y,.025),(11.02,.167,.049),iron,.006)
        b('Rail head',(s*57.87,y,.046),(10.966,.086,.059),nickel,.008)
        b('Offset cap',(s*57.87,y,23.831),(11.207,.229,.171),iron,.016)
        for a in (-1.27,1.27):
            b('Shoe',(x+a,y,.204),(.652,.543,.244),teal,.017)
            t('Keeper',(x+a,y-.312,.173),(x+a,y+.293,.173),.129,nickel,16)
            b('Suspension yoke',(x+a,y,23.613),(.523,.35,.438),gold,.023)
    for j in range(6):
        x=s*(52.61+j*2.057)
        b('Track seat',(x,-33.598,.009),(.261,1.56,.018),nickel)
        b('Hanger',(x,-33.567,24.077),(.214,1.463,.401),teal,.023)
        spar('Attachment',(x,-33.726,24.079),(x,-32.514,25.61),.188,.237,iron,.012)
    b('Jamb',(s*52.787,-32.47,11.883),(.697,1.562,23.759),teal,.085)
    b('Safety return',(s*52.788,-33.323,2.3),(.581,.19,4.48),gold,.034)
    for j in range(5):
        b('Jamb light',(s*52.803,-33.317,6.179+j*3.776),(.293,.172,1.484),lamp,.028)
    # Power pickup and flexible hose loop stop at their actual sockets.
    x=s*54.091
    b('Hydraulic cardan',(x,-34.76,.869),(1.09,.784,1.738),iron,.088)
    b('Service cover',(x,-35.147,.863),(.914,.131,1.457),cream,.033)
    for h in (1.201,1.384):b('Induction grille',(x,-35.222,h),(.631,.081,.107),teal,.018)
    for a in (-.221,.221):
        t('Collar',(x+a,-35.311,.782),(x+a,-35.117,.782),.088,nickel,12)
    hose('Return hose',[(x-.221,-35.292,.782),(x-.221,-35.459,.664),(x-.159,-35.476,.356),
                         (x,-35.499,.306),(x+.171,-35.47,.387),(x+.221,-35.459,.631),(x+.221,-35.292,.782)],.052,grip)
for j in range(11):
    x=(j-5)*9.31
    b('Threshold strip',(x,-33.81,.014),(9.267,.347,.027),nickel,.011)
    b('Dust seal',(x,-33.543,.016),(9.284,.141,.026),grip,.011)
    for dx in (-4.347,-2.3,0.,2.3,4.347):
        t('Drain plug',(x+dx,-33.81,.02),(x+dx,-33.81,.028),.041,iron,8)
close()


part('HangarLoadStep')
# Weighted inspection lamp, between the tripod and trolley. Its spot sits below the baffle.
for y in (-22.96,-22.393):
    b('Lifting foot',(1.2,y,.054),(.822,.143,.108),iron,.023)
b('Ballast',(1.20,-22.677,.174),(.616,.763,.17),teal,.028)
b('Battery',(1.2,-22.666,.406),(.52,.579,.31),cream,.03)
t('Mast',(1.2,-22.68,.479),(1.2,-22.68,2.811),.069,iron)
t('Slide',(1.2,-22.68,1.872),(1.2,-22.68,2.884),.058,nickel)
for z in (.72,1.819,2.744):
    t('Clamp',(1.2,-22.68,z),(1.2,-22.68,z+.11),.091,gold)
t('Jib',(1.2,-22.741,2.824),(1.2,-21.104,2.824),.051,teal)
spar('Knee',(1.2,-22.68,2.087),(1.2,-21.586,2.832),.046,.065,nickel,.007)
b('Back plate',(1.20,-21.2,2.798),(1.16,.323,.156),iron,.024)
for x in (.929,1.471):b('Opal task light',(x,-21.2,2.719),(.512,.267,.049),lamp,.008)
hose('Lamp flex',[(1.34,-22.44,.548),(1.28,-22.421,.638),(1.271,-22.68,.796),
                  (1.273,-22.682,2.766),(1.233,-22.631,2.881),(1.251,-21.243,2.878)],.017,grip)
# Rear plate bears on the existing south lip. Overlap the concrete by a
# handspan. Shoes below the table meet the lower lane at the site datum.
b('Rubber sill',(0.,-.431,-.05),(5.72,.78,.10),grip,.029)
b('Landing plate',(0.,.003,-.094),(5.668,1.581,.159),iron,.017)
b('Deck',(0.,.151,-.009),(5.60,1.186,.019),nickel,.007)
for s in (-1.,1.):
    x=s*2.683
    for y in (-.434,.593):
        t('Gate post',(x,y,-.043),(x,y,1.071),.047,teal)
        t('Post shoe',(x,y,-.016),(x,y,.142),.093,nickel,12)
        t('Index',(x,y,.726),(x,y,.916),.052,gold)
    for h in (.54,1.062):t('Railing',(x,-.467,h),(x,.634,h),.045,teal)
    b('Scissor channel',(s*1.96,.028,-1.684),(.625,1.444,.367),iron,.034)
    for k in (-1.,1.):
        spar('Crossed beam',(s*1.96+k*.094,k*.588,-1.521),(s*1.96+k*.094,-k*.588,-.171),.136,.125,gold,.014)
    t('Boss',(s*1.96-.218,.0,-.83),(s*1.96+.218,.0,-.83),.141,iron,16)
    b('Piston shoe',(s*.79,0.,-1.577),(.443,1.31,.53),iron,.024)
    t('Valve cylinder',(s*.79,-.51,-1.343),(s*.79,.227,-.461),.146,teal,16)
    t('Piston',(s*.79,.131,-.606),(s*.79,.52,-.13),.083,nickel,12)
    b('Corner flag',(s*2.44,.824,-.107),(.623,.088,.171),gold,.015)
for x in (-.83,.83):
    b('Sleeve case',(x,0.,.346),(1.148,.77,.683),teal if x<0 else cream,.044)
    b('Seal line',(x,0.,.564),(1.16,.778,.029),grip,.006)
    for s in (-1.,1.):
        b('Transport band',(x+s*.377,0.,.347),(.064,.797,.689),gold,.007)
    b('Inset grip',(x,.401,.383),(.355,.041,.114),iron,.005)
    t('Folding handle',(x-.14,.431,.381),(x+.14,.431,.381),.017,nickel)
close()

part('TowerLouvres')
def radial(i,r,z):return (r*cos(i*tau/32.),r*sin(i*tau/32.),z)
for i in range(32):
    a,bp=i,i+1
    if i%8<5:
        # Main service deck is shadowed by asymmetric solar shades. Keep the
        # panoramic centre unobstructed and return each fin to a mullion.
        for j in range(2):
            dist=16.458+j*.331
            height=71.798-j*.139
            spar('Sun breaker',radial(a,dist,height),radial(bp,dist,height),.381,.086,cream if j==0 else teal,.011)
        for k in (a+.17,bp-.17):
            spar('Fin return',radial(k,15.943,70.057),radial(k,17.062,71.633),.072,.128,nickel,.011)
    if i%4 in (1,2):
        spar('Recess',radial(a+.034,15.33,66.67),radial(bp-.034,15.33,66.67),.194,.393,iron,.019)
        spar('Work light',radial(a+.097,15.46,66.701),radial(bp-.097,15.46,66.701),.081,.109,lamp,.009)
    for k in (a+.333,a+.667):
        spar('Secondary glazing bar',radial(k,15.072,66.29),radial(k,15.97,71.77),.072,.134,nickel,.004)
    if i%4==0:
        p=radial(a,15.917,72.95)
        t('Corner lamp collar',p,radial(a,15.917,73.259),.25,iron)
        t('Tower lamp',radial(a,15.917,73.249),radial(a,15.917,73.593),.119,marker)
for s in (-1,1):
    for a in (-1,1):
        p=(a*.266,s*6.75,76.154)
        t('Aerial stay',p,(a*3.786,s*7.26,73.723),.065,nickel)
        b('Heel',(a*3.76,s*7.26,73.618),(.39,.45,.426),iron,.047)
close()

part('ShoreService')
for x in (-.959,.959):
    b('Foot',(x,0.,.046),(.241,1.38,.092),iron,.009)
    b('Bearing block',(x,0.,.123),(.349,1.166,.149),sill,.019)
b('Plinth',(0.,0.,.251),(2.328,1.166,.211),teal,.052)
b('Drive cabinet',(0.,0.,.945),(2.303,1.123,1.328),cream,.079)
for x in (-.653,.673):
    b('Inspection port',(x,-.559,.974),(.798,.033,1.003),iron,.038)
    b('Inlet',(x,-.596,.946),(.771,.047,.825),teal,.013)
    for j in range(8):
        b('Louvre',(x,-.625,.723+.076*j),(.624,.088,.032),nickel,.006)
    b('Gauge fitting',(x,-.622,1.397),(.367,.063,.052),gold,.012)
for x in (-.94,.94):b('Protective corner',(x,.563,.818),(.094,.103,.903),teal,.014)
b('Lid',(0.,0.,1.63),(2.413,1.167,.163),teal,.043)
b('Back rest',(.12,.511,1.337),(.881,.248,1.977),iron,.031)
b('Terminal board',(.12,.379,1.921),(.781,.115,.487),gold,.011)
for i in range(3):
    x=-.101+i*.219
    t('Coupling',(x,.257,1.971),(x,.354,1.971),.071,teal,14)
    t('Polar cap',(x,.246,1.971),(x,.262,1.971),.059,nickel,14)
for s in (-1,1):
    x=s*1.384
    t('Spindle',(x-s*.32,0.,.867),(x+s*.222,0.,.867),.134,nickel,18)
    for edge in (x-.171,x+.171):
        t('Bobbin cheek',(edge-.019,0.,.867),(edge+.019,0.,.867),.387,teal,22)
    t('Cable wound',(x-.158,0.,.867),(x+.158,0.,.867),.324,grip,24)
    for i in range(5):
        t('Cable layer',(x-.147+i*.06,0.,.867),(x-.103+i*.06,0.,.867),.335,iron,24)
    hose('Slack hose',[(x,-.29,.745),(x,-.48,.375),(x,-.675,.168),(x-.124*s,-.812,.14),(x-.26*s,-.721,.252),(x-.29*s,-.571,.392)],.046,grip)
for i in range(3):b('Pilot',(i*.086-.08,-.575,1.347),(.06,.038,.034),marker if i==0 else grip,.006)
close()
finish()
