"""Transfer sheds at the airfield end of Meridian line 2 and a recovery yard
at its approach to the outskirts. Fronts face Unreal +Y. Pad top is Z=0.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *
begin('Corridor')
jade,rust,cream,white='GalleryTeal','OxidePrimer','ServiceIvory','CeramicLagging'
iron,steel,road,paint='MillSteel','BrushedNickel','ApronGrit','CraneOchre'
cast='CastAggregate'
dark='WindowGasket'
glass='BottleGlass'
slot(glass,'/Game/Survey/Port/M_Glass',(.057,.138,.142))
def slab(name,x,y,z,w,d,h,mat,r=0.):
    box(name,(x,y,z+h*.5),(w,d,h),mat,r)
def wrap(name,x,y,z,w,d,h,mat,r=.35):
    poly=[(x+u,y+v) for u,v in rounded(w,d,min(r,.38*min(w,d)),3)]
    sheet(name,poly,z,z+h,mat)
def tube(name,x,y,z,length,r,mat,n=16):
    pin(name,(x,y,z),(x,y,z+length),r,mat,n)
def elbow(name,points,r,mat):
    rail(name,points,r,mat,10)
def skid(x,y,z,mat):
    wrap('Despatch cassette',x,y,z,2.52,7.08,2.18,mat,.16)
    for side in (-1,1):
        for dx in (-1.12,1.12):
            slab('Crash corner',x+dx,y+side*3.522,z,.235,.207,2.343,steel)
        slab('Gasket',x,y+side*3.54,z+.21,2.,.086,1.766,dark)
        for s in (-1.,1.):
            slab('Door',x+s*.485,y+side*3.59,z+.253,.914,.057,1.665,mat)
            slab('Pin',x+s*.26,y+side*3.638,z+.337,.067,.065,1.439,iron)
    for dy in (-2.86,-.785,.785,2.86):
        slab('Lift band',x,y+dy,z+.006,2.61,.156,2.214,iron)
def apron(w,d):
    # The foundation depth takes up the measured slope from back to front.
    wrap('Buried wall',0.,0.,-4.15,w-.3,d-.3,3.978,cast,.79)
    wrap('Concrete return',0.,0.,-.28,w,d,.233,cream,1.01)
    wrap('Working surface',0.,0.,-.05,w-.13,d-.13,.05,road,1.1)
    for side in (-1,1):
        x=side*(w*.5-1.7)
        for j in range(4):
            slab('Wheel stop',x,-d*.33+j*d*.224,.0,.32,6.1,.284,paint)
        for j in range(6):
            slab('Drain',side*(8.1+3.33*j),-d*.5+.61,.0,2.97,.354,.019,iron)
        for j in range(3):
            slab('Infeed',side*5.14,-d*.5+.412+2.7*j,.0,.145,2.33,.011,cream)
    for dx in (-18.,-9.,0.,9.,18.):
        slab('Crown joint',dx,-9.12,0.,.054,20.42,.007,iron)
def lamps(x,y,z,dir):
    tube('Mast',x,y,0.,z,.171,iron)
    tube('Sleeve',x,y,.0,2.08,.269,paint)
    beam('Lamp arm',(x,y,z-.68),(x+dir*2.19,y,z+.56),.21,.232,iron)
    slab('Photometric hood',x+dir*2.14,y,z+.27,1.88,.86,.394,jade)
    slab('Frosted lens',x+dir*2.14,y,z+.16,1.61,.758,.119,cream)
def blade(x,y,z,d):
    slab('Pier',x,y,z,.273,d,3.72,cream)
    for s in (-1,1):
        slab('Column flange',x,y+s*d*.46,z,.535,.145,3.73,white)
def hatch(x,y,z,w,h):
    slab('Bay seal',x,y,z,w,.28,h,iron)
    slab('Door',x,y-.15,z,w-.57,.18,h-.18,jade)
    for j in range(1,int(h)):
        slab('Shutter',x,y-.25,z+j,w-.66,.081,.09,steel)
    for sign in (-1.,1.):
        slab('Side land',x+sign*(w*.5-.159),y-.073,z,.315,.54,h+.2,cream)
        tube('Bumper',x+sign*(w*.5+.26),y-.94,z,1.06,.181,paint,8)
def barrel(x,y,r,h,mat):
    turned('Process cylinder',(x,y,0.),(0.,0.,1.),[(.07,r*.82),(.57,.97*r),(.82,r),
        (h-1.1,r),(h-.62,r*.914),(h-.21,r*.669),(h,.461*r)],mat,24)
    for z in (.853,h*.46,h-1.36):
        tube('Compression band',x,y,z,.265,r+.061,iron,24)
    tube('Head',x,y,h-.04,.62,.431*r,steel)
    tube('Valve',x,y,h+.51,.54,.142*r,jade)
    tube('Hold-down',x,y,.0,.372,r*1.03,cast,20)
def girder(x,y,z,width,depth,mat):
    for dx in (-width*.48,width*.48):
        slab('Pier',x+dx,y,0.,.541,depth,z,mat)
        slab('Pier collar',x+dx,y,.0,.85,depth+.24,.75,cast)
        beam('Knee',(x+dx,y,z-3.),(x+dx*.62,y,z-.25),.361,depth,mat)
    slab('Span',x,y,z-.17,width,depth,.772,mat)

part('LoopThroat')
# Stretch X between the pad and road verge. Top centre is on its datum.
slab('Bridge',0.,0.,-.32,20.,11.2,.32,road)
for s in (-1.,1.):
    slab('Edge beam',0.,s*5.61,-.41,20.,.359,.514,cast)
    slab('Verge',0.,s*4.886,0.,19.71,.177,.011,cream)
    for dx in (-9.,-6.,-3.,0.,3.,6.,9.):
        slab('Marker',dx,s*5.61,.103,.202,.164,.799,iron)
        slab('Reflector',dx,s*5.61,.79,.221,.188,.201,paint)
    slab('Kerb guard',0.,s*5.61,.537,18.295,.115,.178,steel)
for dx in (-8.,-4.,0.,4.,8.):
    slab('Divider',dx,0.,0.,2.13,.18,.014,cream)
close()

part('SideLanding')
apron(64.,42.)
# Bonded cargo is kept under a pass-through roof beside a pressure office.
wrap('Receiving shelter',-10.,8.,.0,39.,20.,8.97,white,1.03)
wrap('Dark window header',-10.,8.,8.78,39.42,20.44,.575,iron,.79)
wrap('Return cornice',-10.,8.,9.328,40.54,21.35,.54,jade,.655)
for j in range(4):
    x=-24.15+9.53*j
    hatch(x,-2.075,.0,7.36,6.13)
    slab('Spandrel',x,-2.12,6.73,8.72,.258,1.47,iron)
    for k in (-1.,0.,1.):
        slab('Wired lights',x+2.773*k,-2.269,6.853,2.617,.113,1.107,glass)
    section('Sawtooth northlight',[(.0,9.754),(.0,11.373),(.43,11.501),
        (8.29,10.173),(8.44,9.756)],x-3.725,x+3.725,cream)
    slab('Skylight',x,-.033,9.918,7.15,.156,1.29,glass)
    slab('Solar baffle',x,-.11,11.371,7.689,.55,.208,iron)
    for y in (11.92,15.63):
        slab('Plant curb',x,y,9.82,6.12,2.81,.264,iron)
        wrap('Air bath',x,y,10.081,5.86,2.57,1.358,white,.17)
        for side in (-1.,1.):
            tube('Vent shroud',x+side*1.4,y,11.412,.26,1.03,iron,12)
            tube('Fan boss',x+side*1.4,y,11.578,.171,.37,steel,10)
for x in (-28.72,-19.39,-9.89,-.27,9.12):
    slab('Masonry pier',x,-2.294,0.,.528,.727,8.873,cream)
    beam('Canopy knee',(x,-2.528,4.526),(x,-5.87,6.447),.226,.335,iron)
slab('Queue cover',-9.47,-4.313,6.384,39.319,4.97,.312,iron)
slab('Warning lip',-9.47,-6.782,6.284,39.322,.144,.416,paint)
wrap('Sort office',20.21,9.76,0.,17.284,15.54,7.33,jade,.49)
wrap('Vestibule',20.21,9.76,7.242,15.46,14.,3.486,glass,.856)
wrap('Gallery roof',20.21,9.76,10.578,17.77,16.11,.725,cream,1.053)
for i in range(5):
    blade(12.712+i*3.71,2.818,7.16,1.144)
for k in range(2):
    y=-9.4+k*7.87
    girder(20.23,y,9.692,17.993,.845,rust)
    for x in (11.59,28.87):
        slab('End stop',x,y,9.952,1.2,1.681,1.092,iron)
        beam('Runway',(x,-13.52,10.852),(x,11.882,10.852),.617,.837,rust)
slab('Bridge hoist',20.23,-6.27,11.214,18.88,2.059,.874,paint)
slab('Travelling winch',22.41,-6.27,11.968,3.11,2.61,1.204,iron)
for s in (-1.,1.):
    tube('Idle chain',22.41+s*.65,-6.25,7.8,3.549,.052,iron,8)
slab('Spreader',22.41,-6.26,7.52,2.688,5.55,.361,paint)
for x,y,z,mat in [(-24.,-7.,0.,cream),(-19.1,-7.34,0.,jade),(-24.,-7.,2.343,rust),
                  (15.67,-6.43,0.,white),(19.2,-5.18,0.,jade),(19.2,-5.18,2.343,cream),
                  (22.41,-6.22,0.,rust),(25.82,-6.22,0.,white),(25.82,-6.22,2.343,rust)]:
    skid(x,y,z,mat)
lamps(-28.,-15.93,11.,1.)
lamps(28.,-15.93,11.,-1.)
close()

part('BasinManifold')
apron(72.,48.)
# Recovered gas is compressed in the low building, sent over a pipe rack
# to the tall jacketed vessels, then decanted under the apron gantry.
for i,(x,h) in enumerate(((-27.,23.4),(-15.6,20.2),(-4.2,17.9))):
    barrel(x,11.6,4.91,h,cream if i<2 else jade)
    tube('Datum ring',x,11.6,h-4.4,.75,4.944,rust if i!=1 else jade,24)
    elbow('Manifold drop',[(x,11.6,h+.9),(x,11.6,h+2.16),(x,10.52,h+3.18),
           (x,5.264,h+3.18),(x,4.1,h+2.036),(x,4.1,7.45),(x,3.,6.505),(x,1.8,6.505)],.304,iron)
    for z in (9.46,13.676,h+.275):
        slab('Ladder deck',x,5.281,z,3.06,1.965,.264,steel)
        for s in (-1.,1.):
            beam('Bracket',(x+s*1.1,7.29,z-1.72),(x+s*1.1,4.802,z),.134,.218,iron)
    for s in (-1.,1.):
        tube('Rise',x+s*.566,5.087,6.27,h-4.083,.133,paint,8)
for j in range(6):
    x=-31.048+j*8.36
    girder(x,1.858,5.443,3.824,.92,iron)
for k in range(3):
    y=.896+k*.939
    pin('Recovery header',(-32.645,y,6.504),(16.8,y,6.504),.33,cream if k else steel,16)
    elbow('Return',[(16.714,y,6.504),(19.83,y,6.504),(20.93,y,7.714),(20.93,7.5,7.714)],.333,rust)
wrap('Compressor room',19.677,12.633,0.,23.4,17.791,8.559,white,.685)
wrap('Compressor roof',19.677,12.633,8.46,24.15,18.58,.455,rust,.417)
for j in range(4):
    x=11.42+j*5.39
    wrap('Plenum',x,11.792,8.85,4.493,12.87,1.536,jade,.325)
    for k in range(4):
        slab('Louvres',x,7.367+k*2.817,10.337,3.46,2.16,.13,iron)
    for z in range(2,6):slab('Gallery window',x,3.646,z,4.827,.256,.853,glass)
hatch(28.02,3.66,.0,4.151,5.342)
for x in (-22.34,-9.826):
    girder(x,-12.36,6.484,10.76,.872,paint)
    for dx in (-3.71,3.71):
        elbow('Fill riser',[(x+dx,1.78,6.699),(x+dx,-1.824,6.699),
              (x+dx,-2.881,7.72),(x+dx,-14.85,7.72)],.247,steel)
        tube('Isolator',x+dx,-10.84,4.242,3.67,.182,iron)
        tube('Filling bell',x+dx,-10.84,3.995,.54,.451,rust)
    for s in (-1.,1.):
        slab('Hard stand',x+s*4.399,-11.7,.0,.192,15.57,.028,cream)
for x in (16.68,25.93):
    barrel(x,-8.8,3.731,6.46,steel)
    elbow('Inlet',[(x,-8.8,7.23),(x,-8.8,8.359),(x,-7.657,9.461),(x,5.67,9.461),(x,6.64,8.47)],.294,jade)
lamps(32.865,-20.86,12.36,-1.)
lamps(-32.865,-20.86,12.36,1.)
close()

part('PressureLoop')
apron(57.,42.)
for i,x in enumerate((-22.,-12.8,-3.6,5.6)):
    barrel(x,9.37,3.78,11.36,cream if i%2 else jade)
    elbow('Service loop',[(x,9.37,12.11),(x,9.37,13.37),(x,8.411,14.26),(x,3.882,14.26),
        (x,2.749,13.376),(x,2.749,4.37),(x,1.62,3.294),(x,.08,3.294)],.225,steel)
    slab('Brace',x,2.629,0.,.616,.865,3.46,iron)
    if i!=3:
        skid(x,-7.481,0.,white if i else rust)
        skid(x+2.986,-7.481,0.,cream)
for x in (-23.,-17.,-11.,-5.,1.,7.,13.):
    slab('Ground bearing',x,.116,0.,.56,.729,2.97,cast)
pin('Delivery line',(-24.423,.037,3.28),(19.502,.037,3.28),.367,rust,14)
wrap('Valve house',19.41,6.415,0.,13.856,20.394,6.814,iron,.889)
wrap('House eaves',19.41,6.415,6.76,14.877,21.544,.63,cream,.66)
hatch(19.413,-3.762,.0,7.11,5.225)
for k in range(3):
    y=1.+k*5.342
    wrap('Drum footing',20.,y,7.32,9.76,4.662,.55,jade,.274)
    for s in (-1.,1.):
        tube('Intake',20.+2.35*s,y,7.73,.736,2.,steel,18)
        tube('Intake mesh',20.+2.35*s,y,8.37,.177,1.795,dark,18)
lamps(-24.,-16.,9.73,1.)
lamps(25.,-15.,9.73,-1.)
close()
finish()
