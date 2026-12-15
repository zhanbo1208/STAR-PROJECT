"""Meridian, original stands and main concourse, in metres. Deck origins are the bearing planes.
Civil coordinates +east, +north. Workshop vertices use Blender +X east and -Y north.
"""
from pathlib import Path
import math,sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *
begin('Apron')
stone,deck,lens,gravel='CastAggregate','BearingCourse','LowMarker','DustShoulder'
ochre,oxide,teal='CraneOchre','OxidePrimer','GalleryTeal'
steel,nickel,tyre,cream='MillSteel','BrushedNickel','WindowGasket','ServiceIvory'
for key,tint in [(deck,(.24,.22,.19)),(lens,(.18,.65,.59)),(gravel,(.251,.137,.079))]:
    slot(key,'/Game/Survey/Fieldwork/M_'+key,tint)

def register(o):
    # Blender FBX UV V is flipped by the static mesh importer. Lay out in working
    # metres, centred on the slab. Negative UVs are intentional for inlay masks.
    m=o.data
    uv=m.uv_layers.active
    for f in m.polygons:
        for i in f.loop_indices:
            x,y,z=m.vertices[m.loops[i].vertex_index].co
            if abs(f.normal.z)>.10:uv.uv[i].vector=x,1+y
            elif abs(f.normal.y)>abs(f.normal.x):uv.uv[i].vector=x,1+z
            else:uv.uv[i].vector=y,1+z
    return o

def bearing(label,w,d,h,roll):
    # Ramped outer bedding within the nominal pad boundary and measured thickness.
    P=rounded(w,d,.47,4)
    levels=[(-h,0.),(-min(.127,h*.4),0.),(-.101,.013),(-.019,roll-.052),(-.003,roll-.015),(0.,roll)]
    profile=[]
    for z,s in levels:
        profile.append([(x*(w-2*s)/w,y*(d-2*s)/d,z) for x,y in P])
    o=register(shop.loft(label,profile,deck))
    m=o.data
    m.materials.append(bpy.data.materials.get(stone) or bpy.data.materials.new(stone))
    for p in m.polygons:
        if p.normal.z<.45:p.material_index=1

def beacon(x,y):
    box('Flush inset light trough',(x,y,-.039),(2.70,.52,.086),steel,.023)
    for side in (-1,1):
        box('Traffic cap',(x,y+side*.226,.001),(2.60,.055,.018),nickel,.006)
        box('Wing clip',(x+side*1.264,y,.003),(.124,.34,.015),ochre,.006)
    for i in range(6):
        p=x+(i-2.5)*.392
        box('Armoured lens',(p,y,.006),(.332,.279,.026),lens,.009)
        box('Rib',(p+.189,y,.008),(.031,.33,.018),nickel,.005)

for key,w,d in [('SurveyStand',54.,50.),('FreightStand',119.,77.)]:
    part(key)
    bearing('Heat-cured bearing mat',w,d,.80,.41)
    for i in (-1,1):
        for j in (-1,1):beacon(i*w*.44,j*d*.43)
    close()

part('LandingApron')
# The slot drain is open. The inverted channel is 170 mm below the walking surface.
# Header wings break around it rather than covering the grate from below.
register(box('Passenger apron',(.965,0,-.605),(84.07,192.,1.21),deck,.045))
register(box('Outer runner',(-42.331,0,-.605),(1.338,192.,1.21),deck,.044))
box('Drain invert',(-41.366,0,-.69),(.63,191.97,1.04),steel,.019)
for x in (-41.607,-41.125):
    box('Stainless bearing', (x,0,-.084),(.103,191.98,.168),nickel,.012)
for i in (-1,1):
    register(box('Drain stop',(-41.366,i*93.75,-.086),(.384,4.5,.172),deck,.014))
close()

part('ApronGrate')
for side in (-1.,1.):
    box('Side bar',(side*.158,0,-.043),(.039,2.987,.083),steel,.004)
for i in range(42):
    y=(i-20.5)/14.
    box('Cast slot',(0,y,-.031),(.316,.031,.059),steel,.003)
for x in (-.068,.068):box('Long bar',(x,0,-.04),(.013,2.976,.059),nickel,.003)
for y in (-1.458,0.,1.458):
    box('Tie',(0,y,-.044),(.357,.085,.086),steel,.006)
    for x in (-.13,.13):pin('Recess anchor',(x,y,-.009),(x,y,0.),.016,nickel,6)
close()

part('ApronInterceptor')
box('Rodding chamber',(0,0,-.081),(.376,2.992,.161),steel,.015)
for i in (-1,0,1):
    y=i*.994
    box('Flush cover',(0,y,-.016),(.343,.957,.031),nickel,.008)
    for s in (-1.,1.):
        box('Lifting keyway',(s*.098,y+s*.36,-.002),(.062,.144,.005),tyre,.002)
    for j in range(-3,4):
        box('Pressing',(0,y+j*.076,-.003),(.22,.018,.004),steel)
close()

part('SatelliteApron')
register(box('Freight apron',(0.,0.,-6.75),(284.,202.,13.5),deck,.136))
# Head beam and a separate drip edge break the apparent height of the plinth.
for s in (-1.,1.):
    box('Retaining header',(0.,s*101.,-.39),(284.16,.274,.513),stone,.057)
    box('Retaining lip',(0.,s*101.038,-.79),(284.04,.268,.109),steel,.014)
    box('Ramp shoulder',(s*142.,0.,-.39),(.274,201.96,.513),stone,.057)
    box('Drip edge',(s*142.038,0.,-.79),(.268,201.96,.109),steel,.014)
    for i in range(-11,12):
        x=i*12.
        box('Revetment',(x,s*101.,-6.13),(.704,.487,10.87),stone,.078)
    # Insulated water return under the overhanging header. The sleeve and its
    # isolation chests stay inside the 0.46 m recess at the edge of the haul road.
    if s>0:
        for i in range(-3,11):
            a=i*12.
            for off,r,metal in ((-1.393,.103,teal),(-1.658,.068,steel)):
                pin('Utility pipe',(a,101.349,off),(a+12.,101.349,off),r,metal,10)
                pin('Sliding compensator',(a+5.325,101.349,off),(a+5.699,101.349,off),r+.021,nickel,10)
            for x in (a+.074,a+5.917):
                box('Cast fixing',(x,101.169,-1.497),(.169,.357,.694),steel,.025)
                box('Pipe shoe',(x,101.424,-1.509),(.168,.061,.473),ochre,.012)
            if i in (-3,1,7,10):
                p=a+(.796 if i!=10 else 11.207)
                box('Isolation chest',(p,101.226,-1.557),(1.461,.449,1.352),teal,.051)
                box('Cover',(p,101.454,-1.616),(1.317,.052,1.054),cream,.014)
                box('Pull',(p+.51,101.489,-1.603),(.053,.048,.286),steel,.008)
                box('Canopy',(p,101.291,-.842),(1.601,.558,.115),ochre,.025)
                box('Sight glass',(p-.301,101.483,-1.444),(.531,.026,.194),tyre,.006)
    for i in range(-8,9):
        y=i*12.
        box('In situ buttress',(s*142.,y,-6.13),(.499,.784,10.87),stone,.081)
close()
finish()
