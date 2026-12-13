"""Meridian pedestrian precinct. Metres. No markings or text.
The transformer and canopy share the datums of the existing public furniture.
"""
from pathlib import Path
import sys, math
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from Workshop import *
begin('Colonnade')

cream='EnamelCream'
lime='ServiceIvory'
skin='CeramicLagging'
steel='MillSteel'
teal='GalleryTeal'
seal='WindowGasket'
blue='TransitTeal'
brass='DoorBrass'
cast='CastAggregate'
nickel='BrushedNickel'
pane='TransitGlazing'
lamp='LampOpal'
ox='OxidePrimer'
warning='CraneOchre'
def panel(name,x,y,z,w,d,h,mat,edge=0.,rot=None):
    box(name,(x,y,z+h*.5),(w,d,h),mat,edge,rot)
def lid(name,x,y,z,w,d,h,r,mat):
    sheet(name,[(x+u,y+v) for u,v in rounded(w,d,r,3)],z,z+h,mat)
def rod(name,x,y,z,r,h,mat):
    pin(name,(x,y,z),(x,y,z+h),r,mat)
def foot(x,y,z,width=.42):
    lid('Stone seat',x,y,z-.15,width+.31,width+.28,.36,.083,cast)
    lid('Anchor',x,y,z+.17,width+.11,width+.11,.11,.063,steel)
    for a in (-1.,1.):
        for b in (-1.,1.):
            rod('Hold down',x+a*width*.419,y+b*width*.419,z+.265,.028,.056,nickel)
def canopy_lamp(x,y,z,length):
    for s in (-1,1):rod('Light clip',x+s*(length*.5-.14),y,z-.13,.032,.23,steel)
    lid('Channel',x,y,z-.227,length,.334,.13,.092,blue)
    lid('Prismatic lens',x,y,z-.286,length-.14,.221,.08,.081,lamp)

part('RelayCabinet')
# Existing equipment box is 1.42 by .72 by 1.69 m, with two doors to the south.
lid('Fibreglass base',0.,0.,-.05,1.59,.94,.18,.095,steel)
lid('Seat',0.,0.,.06,1.61,.91,.064,.073,cast)
lid('Weather cap',0.,0.,1.668,1.56,.91,.101,.084,teal)
lid('Folded drip',0.,0.,1.755,1.57,.955,.047,.067,nickel)
lid('Shade',0.,0.,1.793,1.51,.898,.098,.088,cream)
for s in (-1.,1.):
    for dx in (-.637,.637):
        panel('Edge guard',dx,s*.347,.118,.095,.086,1.576,teal,.018)
    panel('Skirt',0.,s*.37,.118,1.39,.089,.153,teal,.024)
    panel('Head seal',0.,s*.379,1.535,1.37,.077,.15,seal,.007)
    for p in (-.37,.37):
        panel('Copper bus link',s*.71,p*.87,.153,.076,.085,1.508,brass,.017)
    panel('Service hatch',s*.721,0.,.227,.043,.514,1.213,teal,.011)
    panel('Fabric trim',s*.747,0.,.346,.043,.418,.842,cream,.011)
    panel('Grille recess',s*.761,0.,.924,.045,.369,.183,steel,.009)
    for z in (1.,1.054,1.108):
        beam('Vent return',(s*.787,-.177,z),(s*.787,.177,z),.055,.017,nickel,.004)
    for z in (.31,.81,1.27):
        pin('Hinge',(s*.773,-.223,z),(s*.773,-.223,z+.104),.017,nickel,8)
    panel('Catch latch',s*.791,.169,.695,.043,.062,.18,brass,.014)
panel('Recessed back',0.,-.368,.272,1.19,.077,1.26,teal,.023)
for x in (-.328,.328):
    panel('Return register',x,-.423,1.209,.49,.059,.24,steel,.007)
    for z in (1.238,1.319,1.4):panel('Louvre',x,-.46,z,.483,.039,.015,nickel)
    rail('Feeder conduit',[(x,-.39,.97),(x,-.52,.97),(x,-.52,.126),(x,-.31,.089)],.043,brass,10)
    for z in (.28,.81):
        panel('Tube clamp',x,-.472,z,.137,.179,.049,nickel,.011)
    panel('Inspection plate',x,.433,1.23,.286,.03,.171,steel,.012)
    for h in (1.29,1.343):
        pin('Glass pearl',(x+.092,.439,h),(x+.092,.469,h),.017,lamp if h>1.3 else brass,12)
close()

def cross(x,y):
    # A welded cast-iron crescent, narrowing away from the standard.
    profile=[(-4.7,4.52),(-2.65,4.34),(-.48,4.17),(.18,4.15),(3.82,4.56),(4.82,4.76)]
    for a,b in zip(profile[:-1],profile[1:]):
        beam('Folded beam',(x,y+a[0],a[1]),(x,y+b[0],b[1]),.25,.31,teal,.014)
    for s in (-1.,1.):
        beam('Diagonal tension strut',(x,y,3.02),(x,y+s*2.81,4.43),.117,.135,nickel,.009)
        pin('Anchor axle',(x-.205,y+s*.92,3.49),(x+.205,y+s*.92,3.49),.094,brass,12)
def canopy():
    a,b=-12.,7.75
    for x,y in ((a,7.9),(b,8.8)):
        stop=1.73 if x==b else .04
        panel('Cast column',x,y,stop,.398,.379,4.15-stop,teal,.042)
        if x==a:foot(x,y,.07)
        for h in (2.11,3.07,3.99):
            lid('Column collar',x,y,h,.522,.487,.121,.074,brass)
        cross(x,y)
    for h in (3.66,4.13):
        beam('Tie girder',(a,7.9,h),(b,8.8,h),.32,.24,teal,.017)
    for i in range(12):
        p=a+i*(b-a)/12.;q=a+(i+1)*(b-a)/12.
        h1,h2=(3.71,4.11) if i%2==0 else (4.11,3.71)
        beam('Lattice web',(p,7.9+i*.075,h1),(q,7.975+i*.075,h2),.165,.121,brass)
    for s in (-1.,1.):
        lift=.49 if s<0 else .618
        run=4.67
        z=4.38
        # Each wing pitches inward to a continuous channel on the girder.
        for i in range(6):
            t0=i/6.;t1=(i+1)/6.
            m=cream if i in (0,1,4,5) else pane
            if s>0 and i in (1,4):m=blue
            rings=[]
            for t in (t0,t1):
                x=a+(b-a)*t
                y=7.9+.9*t
                rings.append([(x,y+s*.22,z),(x,y+s*run,z+lift),(x,y+s*run,z+lift+.13),(x,y+s*.22,z+.13)])
            shop.loft('Sunshade leaf',rings,m,.021)
            beam('Standing joint',rings[0][3],rings[0][2],.089,.079,nickel)
        beam('Extruded soffit',(a,7.9+run*s,z+lift),(b,8.8+run*s,z+lift),.161,.19,ox,.018)
        for i in range(1,6):
            x=a+(b-a)*i/6.
            y=7.9+.15*i
            beam('Cross-tie',(x,y,4.14),(x,y+s*run,4.25+lift),.129,.25,steel,.012)
        for i in (1.5,4.5):
            x=a+(b-a)*i/6.
            y=7.9+.15*i+1.81*s
            beam('Lamp track',(x-1.74,y-.077,4.32),(x+1.74,y+.077,4.32),.199,.135,teal)
            canopy_lamp(x,y,4.28,2.68)
    rail('Copper downspout',[(b,8.81,4.47),(b+.29,8.82,4.45),(b+.29,8.82,1.84)],.083,brass)
    beam('Valley trough',(a,7.9,4.35),(b,8.8,4.35),.51,.18,steel,.031)
part('PublicCanopy')
canopy()
close()

# Two of the early shops and an open arcade left in the narrow strip between
# the old transfer road and the tramway. Shop fronts face Blender +Y.
def lightwell(x,y,z,w,h,count,frame,glazing=pane):
    panel('Slotted reveal',x,y-.07,z,w,.135,h,steel)
    panel('Glass set in rubber',x,y+.013,z+.11,w-.16,.056,h-.21,glazing,.016)
    for k in range(count+1):
        panel('Glazing bar',x+w*(k/count-.5),y+.08,z,.073,.16,h,frame,.012)
    for a in (z,z+h*.63,z+h-.063):panel('Transom',x,y+.074,a,w+.05,.134,.093,frame,.011)
    panel('Sill',x,y+.13,z-.054,w+.21,.32,.11,nickel,.015)

def conduit_loop(x,y,z,axis=1):
    s=axis
    rail('Flow and return',[(x,y,z),(x,y+s*.26,z+.17),(x,y+s*.26,z+1.26),(x,y,z+1.44)],.079,brass)
    for dz in (.33,1.03):
        rod('Swage',x,y+s*.26,z+dz,.115,.086,teal)

def door(x,y,z,s,width=1.18):
    panel('Threshold',x,y,z-.039,width+.32,.48,.106,cast,.018)
    panel('Rubber transom',x,y,z,width+.21,.211,2.369,seal,.031)
    panel('Insulated leaf',x,y+s*.091,z+.065,width,.142,2.255,teal,.018)
    panel('Boot plate',x,y+s*.169,z+.083,width-.041,.027,.257,nickel)
    for a in (-1.,1.):
        panel('Masonry return',x+a*(width*.5+.156),y+s*.097,z,.17,.271,2.51,cream,.022)
        panel('Light',x+a*(width*.202),y+s*.171,z+1.116,width*.377,.027,.979,pane,.008)
    for h in (.847,1.199):
        pin('Pull stand',(x-width*.309,y+s*.16,z+h),(x-width*.309,y+s*.27,z+h),.029,steel)
    rod('Handle',x-width*.309,y+s*.266,z+.768,.034,.513,brass)
    panel('Lintel',x,y+s*.077,z+2.353,width+.71,.411,.24,lime,.037)
def base(w,d):
    panel('Footing',0.,0.,-.83,w+.14,d+.11,.87,cast,.064)
    panel('Damp course',0.,0.,.01,w+.11,d+.15,.16,steel,.031)
    panel('Quarried plinth',0.,0.,.15,w+.17,d+.24,.255,cream,.054)
    panel('Goods walk',0.,d*.5+1.28,-.7,w+.147,2.63,.955,cast,.034)
    panel('Heel edge',0.,d*.5+2.63,-.44,w+.15,.42,.54,cast,.046)
    for x in (-.31*w,.31*w):
        panel('Gutter',x,d*.5+2.32,.25,1.62,.255,.025,steel)
        for k in range(14):
            panel('Web',x-.74+.111*k,d*.5+2.32,.263,.035,.257,.014,nickel)
    for x in (-w*.5+.38,w*.5-.38):conduit_loop(x,-d*.5,.43,-1)
    # Roll shutter and airlock occupy different returns. The ramp discharges
    # between the retaining strip and the first wheel track of the service lane.
    x=1.769 if w>12. else 1.13
    y=-d*.5-.124
    panel('Loading platform',0.,y-1.03,-.393,w+.07,2.38,.818,cast,.042)
    panel('Interlock surround',x,y,.398,3.67,.517,3.59,steel,.066)
    panel('Chamber gate',x,y-.26,.477,3.217,.116,3.128,teal,.024)
    for k in range(11):
        panel('Tambour',x,y-.334,.584+k*.266,3.146,.075,.031,nickel)
    panel('Rubber stop',x,y-.346,.448,3.206,.141,.246,seal,.022)
    for s in (-1,1):
        panel('Jamb cap',x+s*1.708,y-.32,.464,.275,.265,3.334,ox,.03)
        panel('Jamb shoe',x+s*1.708,y-.43,.436,.314,.348,.626,warning,.041)
        beam('Shock strut',(x+s*1.744,y-.318,3.151),(x+s*1.744,y-1.987,4.01),.081,.118,brass)
    beam('Rain cap',(x,y-.115,4.205),(x,y-2.265,4.08),4.287,.214,skin,.031)
    canopy_lamp(x,y-1.332,4.093,2.411)
    section('Dock board',[(y-2.18,.441),(y-3.882,.037),(y-3.882,-.25),(y-2.18,-.25)],
            x-1.549,x+1.549,steel,.012)
    for i in range(6):
        t=(i+.5)/6.
        panel('Traction bars',x,y-2.18-1.702*t,.438-.404*t,2.997,.069,.027,nickel)
    for s in (-1.,1.):
        rod('Bollard',x+s*1.811,y-1.909,.423,.132,.961,teal)
        rod('Reflector',x+s*1.811,y-1.909,1.19,.134,.127,warning)
    door(-w*.283,y-.164,.446,-1.)
    for j in range(2):
        panel('Step',-w*.283,y-2.336-j*.38,-.23,1.691,.487,.53-j*.127,cast,.023)
    rail('Handrail',[(-w*.283+.82,y-.565,.379),(-w*.283+.82,y-.78,1.392),
        (-w*.283+.82,y-2.05,1.392),(-w*.283+.82,y-2.946,1.01),(-w*.283+.82,y-2.946,.024)],.047,brass)

part('FirstArcade')
base(14.,6.)
panel('Rear of hall',0.,-.804,.34,14.,4.404,5.34,cream,.052)
panel('Rear beam',0.,-3.,4.16,14.,.38,.41,teal,.019)
for x in (-4.77,0.,4.77):
    # The outermost bay opens into a deep receiving niche.
    if x<4.:
        panel('Limestone wall',x,1.87,.34,4.49,1.21,4.29,lime,.046)
        if x==0.:
            door(x,2.59,.433,1.,1.853)
            panel('Tread',x,2.99,.209,2.31,.723,.134,cast,.018)
        else:lightwell(x,2.487,1.11,3.22,2.04,4,teal)
    else:
        panel('Setback',x,1.41,.35,4.24,.17,3.96,steel)
        panel('Tambour',x,1.523,.44,3.77,.14,3.51,teal,.022)
        for i in range(10):panel('Roller slat',x,1.602,.59+i*.325,3.71,.087,.049,nickel)
        panel('Dock kick',x,1.71,.36,3.64,.247,.33,steel,.033)
        lid('Load sill',x,2.36,.39,3.83,1.808,.193,.091,skin)
        lid('Rubber fender',x,3.251,.371,3.31,.193,.22,.064,seal)
        canopy_lamp(x,2.42,4.16,2.47)
    lightwell(x,1.67,4.63,4.46,1.27,6,steel)
    panel('Ring beam',x,1.896,5.96,4.807,1.23,.226,teal,.03)
# Four ridges draining toward valley stacks behind the shop
panel('Upper slab',0.,-.3,5.57,14.34,5.88,.39,steel,.035)
for i in range(4):
    x=-7.+3.5*i
    section_pts=[(x,-3.13,6.),(x+3.52,-3.13,6.),(x+3.52,-3.13,7.63)]
    shop.loft('Sawtooth',[[(a,y,b) for a,_,b in section_pts] for y in (-3.04,2.1)],skin,.049)
    for y in (-3.15,2.24):
        beam('Light rake',(x,y,6.11),(x+3.51,y,7.766),.244,.171,teal)
    for y in (-2.62,-.83,.96):
        panel('Roof light',x+3.526,y,6.22,.079,1.595,1.179,pane)
    panel('End purlin',x+3.49,-.399,7.57,.295,5.62,.202,teal,.021)
    for yy in (-2.37,-.33,1.72):
        beam('High seam',(x,yy,6.07),(x+3.51,yy,7.71),.093,.086,steel)
for x in (-6.77,-2.32,2.32,6.77):
    panel('Pier',x,2.218,.227,.45,1.717,4.42,cream,.089)
    panel('Jamb',x,3.05,.21,.41,.243,4.53,teal,.044)
    panel('Stone block',x,3.054,.241,.587,.429,.615,cast,.049)
    beam('Lower brace',(x,3.063,3.08),(x,4.994,3.87),.147,.183,teal,.009)
    beam('Upper brace',(x,3.01,4.61),(x,4.977,3.87),.234,.17,teal,.012)
    pin('Tie pin',(x-.194,4.531,3.68),(x+.194,4.531,3.68),.096,brass)
    for y in (-3.079,-.63):panel('Pier return',x,y,.4,.352,.244,5.62,teal,.026)
panel('Canopy lintel',0.,2.93,4.27,14.11,.744,.447,teal,.042)
for i in range(9):
    x=-6.06+i*1.515
    beam('Wired glass shade',(x,3.11,4.52),(x,5.19,3.977),1.504,.12,warning if i%3 else pane,.024)
    beam('Edge extrusion',(x-.75,3.074,4.58),(x-.75,5.245,4.),.117,.163,teal)
beam('Fascia',(-6.96,5.174,3.936),(6.96,5.174,3.936),.211,.212,brass,.023)
for s in (-1.,1.):
    rail('Downpipe',[(s*6.73,5.14,3.952),(s*6.73,5.163,.44),(s*6.337,5.185,.3)],.067,brass)
close()

part('SpoolMart')
base(11.,6.8)
panel('Factory',0.,-.474,.357,10.94,5.858,5.67,teal,.043)
panel('Cap flash',0.,-.49,5.96,11.24,6.27,.237,nickel,.026)
for x in (-4.75,-3.16,-1.57,.02,1.61,3.2,4.79):
    panel('Standing seam at rear',x,-3.433,.39,.153,.15,5.599,nickel)
    panel('Fascia panel',x,2.523,4.28,1.544,.35,1.66,skin if x==1.61 else teal,.017)
for x in (-3.49,3.49):
    lightwell(x,2.72,4.63,3.04,.934,5,brass)
for x in (-5.19,-1.53,2.22,5.19):
    panel('Pier',x,2.77,.375,.36,1.24,3.78,steel,.029)
    panel('Kick',x,3.38,.235,.418,.171,.691,nickel,.022)
panel('Shade',0.,3.38,3.871,11.12,2.58,.242,teal,.033)
panel('Canopy drip',0.,4.693,3.766,11.267,.183,.33,cream,.029)
door(-3.33,2.621,.426,1.,1.269)
panel('Tread',-3.33,3.312,.231,1.866,.876,.119,cast,.026)
panel('Bench support',.362,3.644,.243,3.597,.826,.773,cream,.038)
panel('Bench top',.362,3.712,.991,3.745,1.015,.126,nickel,.04)
for i in range(5):
    x=-1.03+i*.69
    panel('Drawer',x,4.068,.363,.665,.085,.502,teal,.014)
    panel('Finger pull',x,4.13,.71,.324,.08,.061,brass,.016)
for h in (1.088,1.857,2.65):
    panel('Shelf',.335,2.803,h,3.41,.68,.086,steel)
    for i in range(4):
        if i==3 and h>2.:continue
        if i==1 and h==1.857:continue
        x=-.943+i*.79+.045*math.sin(i+6.*h)
        rod('Canister',x,2.834,h+.075,.212,.428+i*.037,cream if i%3 else ox)
        rod('Canister closure',x,2.834,h+.488+i*.037,.218,.061,brass)
canopy_lamp(.33,3.677,3.89,2.94)
# Exposed reels in their own frame. The line leaves the reel over the edge roller.
for x in (2.915,4.587):
    beam('Stand',(x,2.68,.31),(x,3.55,1.82),.183,.203,steel,.017)
    beam('Stand',(x,4.47,.31),(x,3.55,1.82),.183,.203,steel,.017)
    pin('Hub',(x-.147,3.55,1.72),(x+.147,3.55,1.72),.242,brass)
    a=x+.176 if x<3. else x-.176
    pin('Flange',(a-.071,3.55,1.72),(a+.071,3.55,1.72),1.007,ox,24,.027)
pin('Spindle',(2.87,3.55,1.72),(4.652,3.55,1.72),.21,nickel)
pin('Drum',(3.051,3.55,1.72),(4.462,3.55,1.72),.783,seal,24)
for i in range(9):
    x=3.182+i*.141
    turned('Coil',(x,3.55,1.72),(1,0,0),[(-.076,.776),(-.044,.835),(.032,.842),(.071,.801)],brass,20)
rail('Hose tail',[(3.379,4.304,2.047),(3.379,4.608,1.868),(3.379,4.706,1.373),(3.379,4.454,1.154)],.066,brass)
# Offset heat recovery chimney and west-side insulated storage tank
panel('Extraction riser',3.76,-1.696,6.126,2.473,2.83,2.995,steel,.093)
panel('Riser hood',3.76,-1.696,9.027,2.738,3.048,.274,skin,.074)
for j in range(8):
    panel('Vent blade',3.76,-.251,7.11+j*.213,2.09,.319,.132,nickel)
for z in (6.26,6.84,7.44):
    rail('Heat lines',[(2.75,-1.29,z),(-2.361,-1.29,z),(-2.651,-1.29,z+.244)],.121,brass)
for h,r,m in [(6.12,1.3,steel),(6.34,1.17,ox),(7.997,1.24,nickel)]:
    rod('Expansion tank',-3.326,-1.205,h,r,1.66 if m==ox else .243,m)
close()

part('WashArcade')
base(16.,7.2)
# Three openings share a recessed back wall and a ventilated passage.
panel('Rear spine',0.,-2.336,.336,15.973,2.513,4.674,cream,.078)
for x in (-5.166,0.,5.166):
    panel('Shadow box',x,-1.074,.334,4.616,.184,3.467,steel,.021)
    if x==0.:door(x,-.796,.399,1.,2.188)
    else:lightwell(x,-.956,.788,3.887,2.384,5,brass)
    canopy_lamp(x,1.991,4.186,2.847)
    for k in range(4):
        beam('Diagonal brace',(x-1.913+1.287*k,3.31,3.57),(x-1.913+1.287*k,3.601,4.11),.134,.107,teal,.013)
    panel('Parapet slab',x,3.487,4.318,4.788,.813,1.46,cream,.048)
    panel('Recess',x,3.904,4.535,4.259,.086,.964,cast,.019)
    for k in range(9):
        panel('Return rib',x-1.94+k*.485,3.977,4.481,.122,.181,1.09,cream)
for x in (-7.74,-2.58,2.58,7.74):
    panel('Column',x,3.38,.288,.51,.8,5.558,cream,.033)
    panel('Padstone',x,3.38,.199,.69,.919,1.,cast,.049)
    panel('Head stone',x,3.38,3.713,.76,1.021,.52,lime,.071)
    panel('Jamb',x,-.879,.381,.451,.619,4.251,teal,.021)
    panel('Rafter',x,1.332,3.823,.384,4.715,.563,steel,.063)
    rod('Stanchion',x,3.39,5.733,.089,1.879,steel)
    rod('Pivot',x,3.39,7.395,.162,.16,brass)
panel('Gallery deck',0.,0.,4.179,16.231,7.863,.397,skin,.044)
panel('Fascia',0.,3.438,5.748,16.254,1.241,.215,lime,.037)
panel('Rear upstand',0.,-3.44,4.564,16.,.88,.817,teal,.036)
for s in (-1.,1.):
    panel('Return parapet',s*7.69,0.,4.52,.587,7.25,.92,lime,.055)
    for k in range(6):
        beam('Fixed louvre',(s*7.806,-.56+k*.65,.376),(s*7.806,.058+k*.65,4.065),.248,.193,ox,.01)
# Sun sail cut in panels, catenary sag across supporting cables
for i in range(3):
    x=-7.74+i*5.16
    rings=[]
    for j in range(9):
        t=j/8.;u=x+5.16*t
        a=7.373-2.06*t*(1.-t)
        b=5.35-.7*t*(1.-t)
        rings.append([(u,3.38,a),(u,-3.37,b),(u,-3.37,b+.057),(u,3.38,a+.057)])
    shop.loft('Coated canvas',rings,cream if i!=2 else skin)
    rail('Sewn edge',[ring[0] for ring in rings],.055,ox)
    beam('Tie',(x,3.39,7.4),(x,-3.46,5.165),.095,.106,steel)
close()

part('LoadingCurb')
# The broad axes are snapped to grade independently of the upright shop.
panel('Old loading walk',0.,.982,-.264,1.,17.28,.339,cast)
for y in (-7.547,9.449):
    panel('Cut granite',0.,y,-.107,1.,.386,.225,cream)
    panel('Shallow drain',0.,y+.244,-.111,1.,.116,.188,steel)
close()

part('RoadSlot')
# Fits one of the four .90 x .41 m catch pits at the shallow curb.
lid('Cast frame',0.,0.,-.025,1.071,.527,.039,.051,cast)
lid('Depth',0.,0.,.013,.934,.414,.019,.033,seal)
for i in range(12):
    panel('Drain slot',-.4213+.0766*i,0.,.032,.029,.383,.014,steel)
panel('Stiffener',0.,0.,.026,.928,.032,.018,nickel)
for s in (-1.,1.):panel('Edge',0.,s*.201,.025,.95,.029,.023,steel)
close()
finish()
