"""Geological Exchange. All points below use the installed site coordinates in metres."""
from pathlib import Path
import sys,json
from math import sin,cos,pi,tau,radians
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from Workshop import *

begin('Assay')
colours=dict(Petrol=(.032,.118,.126),GlazeCream=(.634,.59,.479),LockerSteel=(.413,.443,.45),
             SatinBrass=(.606,.336,.128),Graphite=(.025,.041,.049),GalleryWall=(.265,.29,.275),
             Aperture=(.028,.061,.065),Phosphor=(.086,.233,.218),WarmOpal=(1.,.806,.504),
             ClottedOre=(.337,.137,.042),CoreWax=(.453,.35,.178),Silicate=(.505,.37,.221))
for name,rgb in colours.items():slot(name,'/Game/Survey/Fieldwork/M_'+name,rgb)
blue,ivory,metal,gold,rubber,wall,black,beamlight,glow,ore,wax,stone=colours
slate='MillSteel'
red='OxidePrimer'
rock='CastAggregate'
def e(p):return (p[0],-p[1],p[2])
def b(label,p,dim,mat,r=0.,R=None):
    return box(label,e(p),dim,mat,min(r,.43*min(dim)),R)
def t(label,a,c,r,mat,n=14,edge=0.):return pin(label,e(a),e(c),r,mat,n,edge)
def d(label,x,y,z1,z2,r,mat,n=18,edge=0.):return t(label,(x,y,z1),(x,y,z2),r,mat,n,edge)
def h(label,nodes,w,mat,n=10):return rail(label,[e(p) for p in nodes],w,mat,n)
def link(label,a,c,w,depth,mat,r=0.):return beam(label,e(a),e(c),w,depth,mat,r)
def lathe(label,p,axis,profile,mat,n=36):return turned(label,e(p),e(axis),profile,mat,n)
def rim(label,p,axis,R,r,mat,n=32,m=8):
    a=Vector(e(axis)).normalized()
    centre=Vector(e(p));u=a.orthogonal().normalized();v=a.cross(u)
    verts=[tuple(centre+(u*cos(tau*i/n)+v*sin(tau*i/n))*(R+r*cos(tau*k/m))+a*r*sin(tau*k/m)) for i in range(n) for k in range(m)]
    idx=lambda i,k:(i%n)*m+k%m
    faces=[(idx(i,k),idx(i+1,k),idx(i+1,k+1),idx(i,k+1)) for i in range(n) for k in range(m)]
    return shop.object_from_faces(label,verts,faces,mat,0.)
def pull(x,y,z,length=.18):
    k=length*.5
    for s in (-1.,1.):
        t('Tapped socket',(x+s*k,y+.017,z),(x+s*k,y-.011,z),.016,rubber)
    h('Rolled pull',[(x-k,y,z),(x-k,y-.017,z),(x-k+.008,y-.028,z),(x-k+.021,y-.032,z),
       (x+k-.021,y-.032,z),(x+k-.008,y-.028,z),(x+k,y-.017,z),(x+k,y,z)],.0103,metal)
def lock(x,y,z):
    t('Quarter turn recess',(x,y+.002,z),(x,y-.005,z),.014,rubber)
    t('Lock barrel',(x,y-.003,z),(x,y-.008,z),.0105,gold,14)
    b('Tang',(x,y-.008,z),(.014,.002,.003),rubber)
def lamina(label,x,y,z,w,l,depth,r,mat,outer=0.):
    panel=[(x+u,-y+t) for u,t in rounded(w,l,r,5)]
    return sheet(label,panel,z,z+depth,mat,outer)

# The public case retains the 3400 by 800 mm standing footprint. Rear access
# is recessed 190 mm for the clerk's boots and the soft hem of the coverall.
part('AssayCabinet')
b('Inset plinth',(0.,2.,.154),(3.16,.57,.108),rubber,.016)
b('Replaceable toe protector',(0.,1.71,.163),(3.122,.023,.062),metal,.006)
b('Pedestal carcass',(0.,1.929,.558),(3.355,.598,.713),rubber,.025)
b('Soil return',(0.,1.628,.232),(3.371,.052,.07),metal,.013)
b('Base rail',(0.,1.645,.277),(3.32,.094,.029),ivory,.007)
b('Recess below worktop',(0.,1.651,.876),(3.405,.092,.098),rubber,.012)
for s in (-1.,1.):
    b('End stanchion',(s*1.656,2.,.565),(.092,.794,.735),blue,.023)
    b('Nickel leading corner',(s*1.664,1.606,.561),(.056,.027,.716),metal,.011)
    b('Cream return',(s*1.699,2.036,.563),(.016,.633,.526),ivory,.006)
    b('Return insert',(s*1.707,2.042,.575),(.009,.594,.43),blue,.004)
    for i in range(7):
        b('Cooling slot',(s*1.711,2.061,.406+.041*i),(.009,.32,.013),rubber,.004)
    for i in range(3):
        x=s*(.298+.512*i)
        b('Under bench divider',(x,2.214,.521),(.034,.318,.626),ivory,.009)
for col in range(4):
    x=(col-1.5)*.799
    b('Enamel drawer jamb',(x,1.628,.552),(.787,.043,.563),ivory,.009)
    for tier,(z,dz) in enumerate(((.426,.272),(.695,.243))):
        b('Softened drawer nose',(x,1.601,z),(.766,.029,dz),blue,.009)
        b('Silicone reveal',(x,1.585,z+dz*.5-.042),(.605,.013,.049),rubber,.005)
        b('Radius pull',(x,1.572,z+dz*.5-.033),(.58,.034,.019),metal,.008)
        b('Oxide edge',(x+.191,1.576,z+dz*.5-.056),(.117,.006,.004),gold,.001)
        if not tier and col in (0,3):lock(x-.298,1.584,.361)
for x in (-1.599,-.799,0.,.799,1.599):
    b('Interleaf',(x,1.611,.553),(.008,.027,.566),rubber,.003)
b('Metal cap',(0.,1.626,.851),(3.213,.073,.029),metal,.008)
# Finished upper plane Z = 1.050. Continuous body, separate brass rub rail,
# flush ivory bloom line and compression gasket.
lamina('Tray bed',0.,1.94,.91,3.645,.969,.042,.115,rubber,.009)
lamina('Brass rub rail',0.,1.94,.94,3.70,1.03,.036,.119,gold,.007)
lamina('Perimeter joint',0.,1.94,.973,3.69,1.026,.012,.119,rubber,.003)
lamina('Silicate composite',0.,1.94,.981,3.70,1.03,.069,.119,stone,.012)
for x in (-1.45,1.525):
    d('Rear conduit grommet',x,2.348,1.049,1.057,.046,rubber,24)
    d('Inner gland',x,2.348,1.055,1.059,.032,metal,24)
    d('Open gland',x,2.348,1.058,1.06,.022,rubber)
close()

# Mechanical assembly only. The original needle, its axis in the site frame
# and the eleven labelled increments stay live. Front is towards -Y.
part('PressureInstrument')
lamina('Seal foot',1.39,1.792,1.05,.236,.218,.011,.031,rubber,.003)
lamina('Narrow stand',1.39,1.792,1.060,.227,.209,.024,.030,metal,.005)
b('Column',(1.39,1.766,1.176),(.090,.086,.209),blue,.017)
b('Reed strip',(1.39,1.721,1.177),(.045,.008,.202),gold,.003)
for sx in (-1.,1.):
    for sy in (-1.,1.):
        d('Secured stud',1.39+.082*sx,1.792+.076*sy,1.083,1.09,.011,rubber,6)
    link('Saddle casting',(1.39,1.768,1.127),(1.39+.091*sx,1.768,1.221),.023,.029,metal,.006)
lathe('Oil filled housing',(1.39,1.69,1.37),(0.,1.,0.),[(.008,.193),(.013,.204),(.049,.205),(.068,.196),(.083,.179),(.09,.162)],metal,64)
lathe('Dark ground dial',(1.39,1.69,1.37),(0.,-1.,0.),[(-.012,.198),(-.004,.198),(.0,.194)],black,64)
for rad,radial,y,mat in ((.199,.008,1.689,metal),(.206,.004,1.696,gold),(.187,.0025,1.6895,ivory),
                         (.131,.0013,1.69,metal),(.027,.005,1.689,gold)):
    rim('Graduation ring',(1.39,y,1.37),(0,1,0),rad,radial,mat,56)
# Tick marks are those supplied by the gameplay component. The screw is on
# the real axis and occludes only the pin end of the needle.
t('Bearing washer',(1.39,1.692,1.37),(1.39,1.662,1.37),.022,metal,24,.002)
t('Bearing boss',(1.39,1.665,1.37),(1.39,1.654,1.37),.012,gold,16)
b('Setting slot',(1.39,1.654,1.37),(.013,.002,.0027),rubber)
for a in (67.5,157.5,247.5,337.5):
    x=1.39+.2*cos(radians(a))
    z=1.37+.2*sin(radians(a))
    t('Flush screw',(x,1.699,z),(x,1.677,z),.0073,rubber,10)
t('Feed boss',(1.39,1.77,1.37),(1.39,1.845,1.37),.064,blue,20)
t('Pipe union',(1.39,1.825,1.37),(1.39,1.888,1.37),.035,gold,8)
h('Reference pressure capillary',[(1.39,1.88,1.37),(1.39,1.98,1.37),(1.425,2.071,1.34),(1.501,2.124,1.236),
   (1.525,2.229,1.182),(1.525,2.297,1.157),(1.525,2.348,1.093),(1.525,2.348,1.057)],.012,rubber,14)
d('Grommet lock',1.525,2.348,1.057,1.097,.021,gold,6)
close()

part('CounterReader')
lamina('Monitor heel',.65,2.085,1.050,.533,.228,.021,.043,rubber,.006)
lamina('Stand cap',.65,2.085,1.066,.522,.203,.019,.04,metal,.005)
b('Centre column',(.65,2.153,1.173),(.091,.084,.2),rubber,.018)
t('Inclinometer pivot',(.52,2.12,1.258),(.78,2.12,1.258),.058,metal,18)
b('Instrument case',(.65,2.044,1.291),(.83,.135,.448),blue,.039)
b('Back case',(.65,2.115,1.295),(.768,.043,.396),rubber,.017)
b('Recessed front',(.65,1.975,1.303),(.777,.028,.368),metal,.011)
b('Pressure edge',(.65,1.96,1.302),(.753,.019,.348),rubber,.008)
b('Dark field',(.65,1.948,1.30),(.716,.012,.313),black,.005)
b('Luminous glass',(.65,1.940,1.281),(.62,.01,.238),beamlight,.003)
b('Light hood',(.65,1.941,1.465),(.744,.088,.018),blue,.006)
b('Visible return',(.65,1.914,1.457),(.72,.026,.008),rubber,.003)
for s in (-1.,1.):
    for z in (1.118,1.46):
        t('Case screw',(.65+s*.391,1.988,z),(.65+s*.391,1.977,z),.0069,metal,10)
    for j in range(8):
        b('Convection rebate',(.65+s*(.171+.023*j),2.137,1.358),(.012,.004,.108),slate,.002)
h('Reader supply',[(.66,2.138,1.317),(.659,2.212,1.317),(.657,2.264,1.287),(.662,2.29,1.244),
   (.713,2.32,1.123),(.742,2.32,1.075),(.742,2.32,1.046)],.012,rubber)
d('Data gland',.742,2.32,1.049,1.076,.024,metal,12,.003)
close()

part('WeighStation')
# The existing scanned ventifact stands on the real pan, whose bearing
# surface is 1.20 m high. Preserve its rotation, scale and visible outline.
for x in (-1.077,-.623):
    for y in (1.78,2.02):
        d('Load foot',x,y,1.05,1.069,.026,rubber,18,.003)
        d('Leveller',x,y,1.065,1.09,.022,metal,18,.002)
lamina('Balance frame',-.85,1.9,1.074,.611,.375,.066,.043,ivory,.011)
lamina('Arm relief',-.85,1.9,1.133,.603,.358,.012,.037,rubber,.002)
lamina('Cantilever',-.85,1.9,1.14,.514,.292,.024,.027,blue,.002)
for k in (-1.,1.):
    d('Load cell',-.85+k*.168,1.9,1.153,1.185,.036,metal,18)
lamina('Support pan',-.85,1.9,1.173,.588,.346,.024,.036,metal,.006)
lamina('Non slip pad',-.85,1.9,1.195,.557,.322,.005,.022,rubber,.002)
b('Recess for existing ticket',(-.85,1.71,1.123),(.279,.009,.083),rubber,.004)
for s in (-1.,1.):
    t('Spirit level socket',(-.85+s*.218,1.72,1.109),(-.85+s*.218,1.70,1.109),.0195,metal,18)
    t('Sight glass',(-.85+s*.218,1.7,1.109),(-.85+s*.218,1.697,1.109),.013,black,16)
h('Scale supply',[(-1.11,2.043,1.106),(-1.146,2.117,1.091),(-1.209,2.16,1.064),
    (-1.357,2.237,1.059),(-1.423,2.281,1.083),(-1.45,2.343,1.088),(-1.45,2.348,1.055)],.0077,rubber)
# Empty laydown space in front, upper rolled lip under the two low fingertips.
lamina('Receiving mat',-.099,1.991,1.05,.607,.397,.008,.041,rubber,.003)
lamina('Shallow carrier',-.099,1.994,1.057,.566,.356,.019,.033,metal,.006)
lamina('Moulded bed',-.099,1.994,1.075,.542,.334,.017,.023,rubber,.004)
for s in (-1.,1.):
    b('Side rail',(-.099+s*.269,1.994,1.093),(.019,.314,.045),metal,.007)
    b('Handle mount',(-.099+s*.243,2.085,1.102),(.059,.114,.043),blue,.008)
    b('Return bumper',(-.099+s*.243,1.892,1.101),(.049,.085,.023),blue,.006)
    b('Slim cradle',(-.099+s*.128,1.931,1.097),(.048,.16,.016),wax,.003)
    for k in (-1.,1.):
        b('Lined block',(-.099+s*.128,1.931+k*.054,1.117),(.046,.027,.036),rubber,.006)
# Coarse bedding breaks across the split. The two fresh cut ends meet the same
# cradle, leaving room to reach in from the front and to lift at the corners.
def half(x0,x1,seed,mat):
    rows=[]
    for i in range(8):
        x=x0+(x1-x0)*i/7.
        ring=[]
        for j in range(16):
            a=pi*(j/15.)
            d=.053+.0025*sin(i*.95+seed)+.0015*cos(j*.83+seed)
            ring.append((x,-1.933+d*cos(a),1.105+d*sin(a)))
        rows.append(ring)
    shop.loft('Split basalt core',rows,mat,.001)
half(-.323,-.172,1.61,rock)
half(-.1715,-.128,.9,ore)
half(-.127,-.101,.2,wax)
half(-.1,-.03,.72,ore)
half(-.029,.101,1.2,rock)
half(.102,.123,1.15,ore)
b('Carrier support',(-.099,2.0825,1.102),(.475,.071,.034),metal,.009)
b('Finger rest',(-.099,2.0825,1.12545),(.465,.080,.0169),rubber,.006)
b('Transport tray front',(-.099,1.831,1.087),(.516,.034,.044),metal,.006)
b('Tray catch',(-.099,1.812,1.085),(.089,.012,.031),gold,.004)
# A stack of sealed return tins at the end of the desk. Elastomer feet
# provide the dark contact, brass catches sit outside the sample area.
for j in range(2):
    z=1.05+j*.081
    lamina('Canister foot',-1.50,1.913,z,.316,.35,.007,.042,rubber,.002)
    lamina('Return canister',-1.50,1.913,z+.006,.352,.374,.063,.042,blue,.008)
    lamina('Seal lip',-1.50,1.913,z+.057,.363,.384,.007,.043,rubber,.002)
    lamina('Tin cap',-1.50,1.913,z+.064,.365,.383,.017,.043,ivory,.005)
    for k in (-1.,1.):b('Draw catch',(-1.50+k*.113,1.723,z+.049),(.039,.019,.037),metal,.004)
close()

part('ReferenceLocker')
ax,ay=-2.35,3.05
lathe('Vacuum jacket',(ax,ay,.10),(0.,0.,1.),[(.0,.429),(.041,.461),(.157,.475),(1.346,.475),(1.448,.427)],blue,64)
for z in (.242,.93,1.489):
    lathe('Integral strap',(ax,ay,z),(0,0,1),[(0.,.471),(.005,.49),(.051,.49),(.059,.471)],metal,56)
    for k in range(7):
        a=(k+.4)*tau/7
        s,c=sin(a),cos(a)
        t('Shoulder stud',(ax+s*.482,ay+c*.482,z+.031),(ax+s*.502,ay+c*.502,z+.031),.014,rubber,6)
lathe('Insulated head',(ax,ay,1.538),(0.,0.,1.),[(0.,.421),(.019,.503),(.073,.505),(.093,.469),(.102,.335)],ivory,64)
rim('O-ring',(ax,ay,1.58),(0.,0.,1.),.502,.009,rubber,64)
for s in (-1.,1.):
    x=ax+s*.352
    h('Lid handle',[(x,ay-.146,1.625),(x,ay-.146,1.687),(x,ay-.103,1.706),(x,ay+.108,1.706),
        (x,ay+.146,1.688),(x,ay+.146,1.625)],.018,metal)
    d('Regulator',ax+s*.178,ay,1.633,1.741,.051,gold,8,.005)
    d('Hose gland',ax+s*.178,ay,1.728,1.803,.029,metal,12)
    h('Pneumatic circuit',[(ax+s*.178,ay,1.794),(ax+s*.178,ay+.034,1.857),(ax+s*.178,ay+.109,1.867),
       (ax+s*.178,3.883,1.867),(ax+s*.178,4.007,1.819),(ax+s*.178,4.047,1.741),(ax+s*.178,4.047,.477),
       (ax+s*.178,3.95,.365),(ax+s*.178,3.823,.338),(ax+s*.178,3.672,.339),(ax+s*.178,3.588,.305),
       (ax+s*.178,3.588,.105)],.0185,rubber if s<0 else metal)
    for z in (.73,1.39,1.716):
        b('Pipe clip',(ax+s*.178,4.081,z),(.073,.132,.041),metal,.007)
b('Indicator housing',(ax,2.582,1.16),(.252,.102,.153),rubber,.017)
b('Valve window',(ax,2.53,1.16),(.186,.009,.095),beamlight,.003)
for j in range(4):
    b('Instrument rib',(ax,2.578,.463+j*.067),(.232,.029,.021),metal,.004)
close()

# No visible light is placed above a blocked rafter. Two drop rods and a
# flexible cord transfer the housing to the suspended cable rail.
part('BalanceLight')
b('Fixing channel',(.0,1.452,4.171),(4.02,.151,.095),metal,.014)
for x in (-1.787,-1.261,1.261,1.787):
    b('Beam fixing shoe',(x,1.452,4.349),(.092,.128,.264),rubber,.007)
    b('Ceiling flange',(x,1.452,4.464),(.171,.192,.031),metal,.008)
for x in (-1.341,1.341):
    d('Clevis',x,1.447,4.046,4.155,.039,rubber)
    d('Tension rod',x,1.447,2.871,4.073,.014,metal,12)
    d('Ferrule',x,1.447,2.826,2.989,.034,gold,12)
    d('Nut',x,1.447,2.853,2.877,.043,rubber,8)
h('Woven flex',[(-1.844,1.451,4.125),(-1.858,1.451,3.872),(-1.842,1.451,3.448),(-1.686,1.451,3.109),
   (-1.598,1.451,2.937),(-1.598,1.451,2.842)],.010,rubber)
lamina('Pressing',0.,1.425,2.79,3.778,.306,.072,.088,blue,.013)
lamina('Brass tie',0.,1.425,2.784,3.76,.297,.012,.092,gold,.004)
lamina('Ivory rolled edge',0.,1.425,2.739,3.758,.286,.049,.087,ivory,.008)
lamina('Seal',0.,1.425,2.727,3.681,.235,.019,.071,rubber,.005)
for x in (-1.195,0.,1.195):
    lamina('Warm glass',x,1.425,2.703,1.168,.202,.027,.034,glow,.006)
for x in (-1.716,-.607,.607,1.716):
    b('Housing latch',(x,1.271,2.796),(.048,.018,.078),gold,.006)
    t('Latch pin',(x,1.253,2.817),(x,1.268,2.817),.008,rubber,8)
close()

part('AssayLining')
# Clerestory, acoustic wall and cable routes. Stop at the optical bench's
# 4.127 m back. Keep the existing structural posts and façade clear.
for k in range(12):
    x=(k-5.5)*1.641
    b('Upper lining',(x,4.155,2.052),(1.635,.024,2.113),wall,.008)
    b('Warm splash panel',(x,4.151,.54),(1.632,.034,.863),blue,.006)
    b('Lower kick stop',(x,4.127,.233),(1.63,.019,.18),rubber,.006)
    b('Clerestory frame',(x,4.145,3.104),(1.638,.028,.065),metal,.005)
for s in (-1,1):
    b('Kick rail',(s*4.942,4.131,.968),(9.68,.031,.062),ivory,.007)
    b('Glazing channel',(s*4.94,4.167,4.419),(9.662,.12,.118),blue,.012)
    for j in range(5):
        x=s*(.12+2.09*j)
        b('Transom receiver',(x,4.156,3.776),(.043,.038,1.364),ivory,.006)
    for z in (.67,2.946):
        t('Power ring main',(s*.132,4.09,z),(s*2.74,4.09,z),.025,gold,14)
    for x in (.483,1.65,2.32):
        for z in (.67,2.946):
            b('Clasp',(s*x,4.107,z),(.039,.109,.086),metal,.009)
    b('Service upright',(s*2.76,4.086,1.801),(.137,.099,2.738),metal,.016)
    b('Upright face',(s*2.76,4.031,1.81),(.099,.014,2.615),blue,.005)
    for z in (.681,2.938):
        b('Angle return',(s*2.759,4.046,z),(.176,.17,.164),ivory,.019)
    # Segmented head panels provide scale on the long walk into the hall.
    for i in range(5):
        x=s*(.972+i*1.941)
        for j in range(3):
            y=-2.696+j*2.291
            b('Acoustic soffit',(x,y,4.461),(1.895,2.257,.048),wall,.012)
        b('Ceiling seam',(s*(.021+i*1.941),-.493,4.436),(.055,7.11,.045),metal,.008)
        for y in (-2.418,.161):
            b('Public strip fitting',(x,y,4.329),(1.588,.142,.211),blue,.018)
            b('Glare shield',(x,y,4.218),(1.575,.116,.03),rubber,.004)
            b('Opal inset',(x,y,4.199),(1.53,.073,.019),glow,.006)
close()

part('AccessionCases')
# The original shelf positions, labels and one-to-three bay marks remain in
# service. Add unobstructed guards, sample chocks and slide bearings.
for x in (-7.64,-3.56):
    b('Panel return',(x,2.923,1.534),(.092,.046,2.76),blue,.011)
    b('Panel leading angle',(x,2.899,1.534),(.041,.012,2.76),metal,.004)
    b('Bearing foot',(x,3.351,.154),(.14,.844,.108),rubber,.009)
for bay in range(3):
    x=-5.60+(bay-1)*1.35
    b('Accession lining',(x,3.725,1.94),(1.328,.029,1.876),blue,.006)
    b('Store plinth',(x,3.294,.137),(1.332,1.064,.074),rubber,.006)
    b('Transport bin',(x,3.27,.52),(1.33,1.071,.697),rubber,.016)
    for s in (-1.,1.):
        x0=x+s*.327
        b('Cabinet face',(x0,2.714,.514),(.641,.061,.637),blue,.009)
        b('Upper return',(x0,2.676,.827),(.636,.022,.017),ivory,.002)
        pull(x0,2.674,.732)
        for j in range(4):
            b('Toe vent',(x0,2.682,.286+j*.029),(.318,.008,.014),rubber,.002)
    for k in range(3):
        z=1.27+k*.49
        b('Tray angle',(x,3.116,z+.043),(1.298,.042,.042),metal,.006)
        b('Tray shoe',(x,3.48,z+.069),(1.252,.543,.008),rubber,.003)
        for dx in (-.235,.235):
            for dy in (-.09,.086,.18,.355):
                b('Core chock',(x+dx,3.31+dy,z+.094),(.064,.028,.051),ivory,.007)
    b('Task extrusion',(x,2.981,2.927),(1.338,.109,.058),metal,.01)
    b('Shelf lamp',(x,2.971,2.892),(1.285,.067,.019),glow,.004)
lamina('Sample laydown',-5.603,3.255,1.00,4.427,1.145,.011,.042,stone,.003)
# Contact points for the vice and tools at the public preparation station.
lamina('Vice sole',-4.057,2.905,1.011,.344,.429,.014,.031,metal,.003)
for s in (-1.,1.):
    for k in (-1.,1.):d('Bench bolt',-4.057+s*.143,2.905+k*.176,1.023,1.033,.012,gold,6)
lamina('Packed liners',-4.794,2.962,1.011,.896,.466,.012,.025,rubber,.004)
for j in range(3):
    x=-6.522-.047*j
    lamina('Archive case',x,2.946,1.011+.058*j,.668,.33,.055,.032,ivory if j==1 else blue,.006)
    b('Sealing edge',(x,2.776,1.044+.058*j),(.608,.019,.015),metal,.004)
close()

part('SectionSamples')
# Clear jars belong to the optical bench. A received core is sliced at the
# adjacent vice before sections are packed by surface and returned to storage.
for j,depth in enumerate((.246,.166,.316,.284,.171,.261,.118)):
    x=3.15+j*.195
    y=3.58
    d('Jar seat',x,y,1.745,1.762,.069,rubber,20,.004)
    heights=[1.763,1.763+.32*depth,1.763+.67*depth,1.763+depth]
    for k in range(3):
        d('Fraction',x,y,heights[k],heights[k+1],.057,((wax,ore,rock),(rock,wax,ore),(ore,rock,wax))[j%3][k],16,.001)
    d('Transport seal',x,y,2.211+(j%3)*.065,2.223+(j%3)*.065,.067,rubber,18)
    rim('Ceramic foot',(x,y,1.784),(0.,0.,1.),.062,.005,ivory,18)
    if j in (1,4):
        d('Thin section carrier',x,y,1.97,2.028,.064,ivory,24,.001)
close()

finish()
