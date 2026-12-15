"""Meridian public works, sampled at the 10 to 600 metre views.
The road centreline lies along +X. Dock fronts face Blender +Y.
"""
from pathlib import Path
import sys, math
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from Workshop import *

begin('Freight')
teal='GalleryTeal'
enamel='ServiceIvory'
slab='CastAggregate'
iron='MillSteel'
copper='OxidePrimer'
flax='CraneOchre'
metal='BrushedNickel'
skin='CeramicLagging'
glass='WiredPane'
opal='StationStop'
seal='WindowGasket'
slot(glass,'/Game/Survey/Port/M_Glass',(.054,.104,.127))
slot(opal,'/Game/Survey/Port/M_AmberLight',(.98,.63,.30))

def block(label,x,y,z,w,d,h,mat,edge=0):
    box(label,(x,y,z+h/2),(w,d,h),mat,edge)

def trim(label,x,y,z,w,d,h,mat,curve=.16):
    p=[(x+a,y+b) for a,b in rounded(w,d,min(curve,w*.46,d*.46),2)]
    sheet(label,p,z,z+h,mat)

def sill(x,y,daylight,z=0.):
    # Head, both reveals and projecting edge shield. The roller panel is set
    # 38 cm into the portico. The log carrier passes under a 5.8 m lintel.
    block('Receiver reveal',x,y,z,daylight+1.,.76,6.44,iron)
    block('Pocket shutter',x,y+.42,z+.11,daylight,.18,5.67,teal)
    for j in range(4):
        block('Intermediate slat',x,y+.531,z+1.3*j+.8,daylight,.059,.14,metal)
    for s in (-1,1):
        block('Limestone cheek',x+s*(daylight*.5+.37),y+.49,z-.12,.74,1.23,6.71,slab,.05)
        block('Wheel chock',x+s*(daylight*.5+.36),y+1.08,z-.13,.54,.3,1.73,flax,.06)
    block('Stainless head',x,y+1.63,z+5.97,daylight+1.56,3.43,.43,enamel)
    for s in (-1,1):
        beam('Awning brace',(x+s*daylight*.48,y+3.,z+6.31),(x+s*daylight*.48,y,z+8.),.17,.19,iron)
    block('Task bars',x,y+2.9,z+5.84,daylight*.85,.27,.16,opal)

part('CrossDock')
trim('Storm tank',0.,0.,-4.,98.,58.,4.49,slab,2.06)
trim('Volume',0.,-1.7,.42,96.8,52.,11.48,iron,1.7)
trim('Split deck',0.,-1.54,11.71,98.,53.37,.7,teal,1.48)
for x in (-39.,-22.,-5.,12.):
    sill(x,24.26,10.,.46)
    block('Loading spandrel',x,24.53,8.35,15.5,.55,1.84,glass)
    for j in range(-2,3):
        block('Mullion',x+3.7*j,24.9,8.25,.22,.38,2.15,enamel)
    block('Dock apron fall',x,26.12,.22,16.,5.26,.29,slab)
for x in (-47.7,-30.6,-13.5,3.6,20.7,47.8):
    block('Landing frame',x,24.92,.22,1.08,1.9,11.95,slab)
for s in (-1,1):
    for i in range(5):
        y=-21.+i*9.
        block('Back service cassette',s*48.13,y,.38,1.12,8.7,10.98,teal if i%3 else copper)
        block('Air intake',s*48.74,y,6.51,.34,6.43,2.58,iron)
        for j in range(3):
            block('Intake blade',s*48.92,y,6.76+.99*j,.41,6.65,.092,metal)
for x in range(-42,43,12):
    block('Service court rib',x,-27.22,.27,1.16,2.77,11.9,slab)
    block('Back window return',x-5.,-27.91,3.6,8.74,.53,5.5,glass)
    block('Condenser door',x-5.,-28.25,1.1,9.26,.28,2.47,teal)
# An occupied sorting office, protected roof promenade and service bridge.
trim('Registry base',32.,9.,.4,26.35,33.38,13.84,slab,2.67)
trim('Inset book room',32.,9.,13.87,25.62,32.82,5.97,glass,2.86)
for h in (14.32,17.2,19.61):
    trim('Cut-off brow',32.,9.,h,27.1,34.15,.54,enamel,2.87)
for y in (-3.,3.,9.,15.,21.):
    block('Office pier',44.9,y,9.8,.78,.81,9.97,teal)
for x in (22.7,27.7,32.7,37.7,42.7):
    block('Light fin',x,25.51,.49,1.,1.69,19.39,copper if x==22.7 else enamel)
sill(32.,25.72,5.9,.44)
for y in (-19.,-3.,13.):
    trim('Lantern curb',-15.,y,12.17,54.71,6.8,2.54,skin,1.48)
    trim('Glazed roof strip',-15.,y,14.49,52.,5.81,.56,glass,1.5)
    for x in range(-38,11,6):block('Panel joint',x,y,14.91,.27,6.41,.24,metal)
for x in (19.,30.,41.):
    trim('Access unit',x,-17.,12.22,9.11,12.61,3.36,teal,1.3)
    pin('Intake well',(x,-17.,15.56),(x,-17.,16.36),3.53,iron,12)
    pin('Intake fan',(x,-17.,16.25),(x,-17.,16.44),1.17,metal,8)
rail('Dry air trunk',[(19.,-13.,14.2),(19.,-9.,14.2),(41.,-9.,14.2),(41.,-13.,14.2)],.69,metal)
close()

part('MaterialRecovery')
trim('Tank floor',0.,0.,-4.,98.,58.,4.4,slab,1.35)
# Dark recessed crusher deck inside a series of freestanding concrete bays.
block('Enclosure',0.,-5.,.38,96.,44.,9.56,teal)
for s in (-1,1):
    for i in range(5):
        y=-22.+i*9.
        block('Transfer panel',s*48.,y,.32,.36,8.58,9.68,iron if i in (1,4) else slab)
    for y in (-24.,-16.,-8.,0.,8.):
        block('Outer buttress',s*48.17,y,.37,1.25,.55,9.51,copper)
for x in range(-44,46,11):
    for y in (-25.,23.9):
        block('Silencer pier',x,y,-1.,.81,1.67,19.3,slab)
        block('Hoist runner',x,y,15.71,1.8,2.,1.32,copper)
    section('Gusset',[(-26.,16.),(24.6,16.),(24.6,17.26),(4.,18.7),(-26.,16.93)],x-.34,x+.34,iron)
    if x<42.:
        # Discontinuous roof opens above sorting bins and crane.
        end=5.8 if x in (-22,22,33) else 25.
        beam('Slight pitch',(x+5.5,-26.,17.21),(x+5.5,4.,18.98),10.79,.34,skin)
        if end>6.:
            beam('Second pitch',(x+5.5,4.,18.93),(x+5.5,end,17.28),10.79,.39,teal)
for y in (-26.,24.6):
    block('Longitudinal',0.,y,16.23,98.18,.71,1.23,copper)
for x in (-33.,-11.,11.,33.):
    sill(x,16.92,10.,.47)
    for dx in (-5.,5.):
        block('Toe wall',x+dx,22.8,.38,.56,10.04,1.13,slab)
    block('High level air intake',x,-27.12,4.,18.7,.51,4.32,glass)
# Dry collection drums run to an enclosed conveyor on the rear elevation.
for x in (-28.,-15.,-2.):
    turned('Vessel',(x,-12.,17.),(0,0,1),[(0.,5.1),(.83,5.25),(5.87,5.25),(7.45,3.45),(7.61,1.18)],enamel,16)
    for h in (19.1,22.2):pin('Vessel hoop',(x,-12.,h),(x,-12.,h+.36),5.34,copper,16)
    pin('Branch',(x,-12.,24.1),(x,-12.,25.58),1.12,metal,12)
rail('Equaliser',[(-28.,-12.,25.59),(-2.,-12.,25.59),(8.,-12.,25.59),(8.,-12.,18.)],.69,iron)
for x in (16.,36.):
    trim('Gravity sorter',x,-18.,17.,14.2,11.93,4.54,iron,.9)
    for j in range(4):
        block('Separator rail',x,-21.9+2.6*j,21.48,13.45,1.26,.77,flax)
close()

part('StackCourt')
# The building and lifting gantry share a two-stage quay plinth.
trim('Service dock',0.,0.,-3.7,97.,58.,4.01,slab,1.27)
trim('Cold store',-9.,-7.,.26,79.,40.,10.7,teal,1.47)
for j in range(4):
    x=-38.+19.*j
    sill(x,13.,9.12,.32)
    block('External cooler',x,-27.47,1.1,15.91,1.35,7.89,iron,.12)
    for i in range(6):block('Slats',x,-28.22,2.+i*1.02,15.47,.28,.26,metal)
    trim('Reflector',x,-6.8,10.72,18.9,41.92,.78,skin,.34)
    for s in (-1.,1.):
        beam('Skylight',(x,-8.2,13.62),(x,-8.2+4.23*s,11.41),15.17,.39,glass)
    block('Ridge cap',x,-8.2,13.39,15.48,1.1,.66,metal)
for x in (-45.,24.):
    block('Road leg',x,26.,.27,1.41,1.66,16.3,copper)
    beam('Stay',(x,26.,15.25),(x,12.,10.6),1.2,1.26,flax)
    block('Roof leg',x,12.,10.31,1.5,1.5,6.31,copper)
    block('End truck',x,19.,15.82,1.9,16.51,1.25,iron)
for y in (13.12,25.12):
    block('Transfer beam',-11.,y,16.72,72.41,1.62,1.89,flax)
    block('Bearing plate',-11.,y,18.58,72.71,1.81,.29,iron)
block('Moving head',-19.,19.,18.82,7.6,14.83,1.64,copper,.13)
for x in (-21.,-17.):pin('Hoisting pair',(x,19.,11.29),(x,19.,19.31),.12,iron,8)
block('Cradle',-19.,19.,10.92,6.5,1.7,.54,flax)
for x in (34.,40.,46.):
    for j in range(4):
        for z in range(1+((int(x)+j)%4)):
            y=-20.+13.*j
            block('Returnable stack',x,y,.31+z*2.9,4.74,12.39,2.85,(copper,teal,enamel,iron)[(j+z*3+int(x))%4],.06)
            for s in (-1,1):block('Handling end',x,y+s*6.14,.39+z*2.9,4.29,.28,2.54,iron)
close()

part('QuarryTube')
# From pier axis to pier axis. Covered sample and aggregate belt with
# separate walk-through galleries along the two sides. Joint cap at +X.
block('Bearer',0.,0.,-.69,31.98,5.97,.75,iron)
for s in (-1,1):
    block('Chase',0.,s*2.6,.02,31.94,.53,.62,copper)
    block('Safety rail',0.,s*2.78,1.16,31.96,.21,.16,metal)
    for x in range(-15,16,5):
        block('Upright',x,s*2.76,.31,.18,.22,.92,iron)
        beam('Belt stay',(x,s*2.6,0.),(x,s*1.21,2.83),.41,.32,slab)
    block('Valance',0.,s*1.71,.22,31.88,.14,2.51,teal)
    block('Sill stripe',0.,s*1.79,1.69,31.86,.16,.33,flax)
section('Roll cover',[(-2.,2.65),(-1.5,3.2),(-.86,3.47),(.86,3.47),(1.5,3.2),(2.,2.65)],-16.,16.,skin)
for x in (-8.,0.,8.,15.84):
    section('Cover crimp',[(-2.04,2.61),(-1.54,3.25),(-.86,3.54),(.86,3.54),(1.54,3.25),(2.04,2.61)],x-.138,x+.138,iron)
block('Seal boot',15.53,0.,-.76,1.,6.31,1.26,metal)
close()

part('FlaredBent')
# Cap at origin. Lower ends extend below nominal datum by 1.8 m.
for s in (-1,1):
    section('Twin stem',[(s*.56,-13.8),(s*1.65,-13.8),(s*1.65,-4.7),(s*2.83,-1.3),
                         (s*2.83,-.9),(s*1.12,-.9),(s*.56,-4.25)],-1.09,1.09,slab,.082)
    block('Anchor shoe',0.,s*1.11,-12.76,2.7,1.7,1.46,iron,.12)
block('Spread foundation',0.,0.,-14.01,4.6,5.14,2.36,slab,.36)
block('Stitch',0.,0.,-4.95,1.96,2.21,.74,copper)
block('Cap beam',0.,0.,-1.66,3.16,6.46,1.17,slab,.22)
block('Seat',0.,0.,-.75,2.07,5.32,.75,iron,.132)
close()

part('SampleLift')
# The enclosed lift straddles the end of the overhead line, with a
# rear lorry pocket under the taller volume. Line enters from -X.
trim('Hopper foundation',0.,0.,-3.4,37.,26.,3.76,slab,1.26)
trim('Screen wing',8.,0.,.32,19.08,23.75,12.88,teal,.87)
sill(8.,11.88,9.,.35)
for s in (-1.,1.):
    for x in (-14.,-2.):
        block('Elevator legs',x,s*7.4,.25,2.28,2.28,20.35,slab,.26)
        beam('Sway brace',(x,s*6.5,3.),(x,-s*6.5,10.9),.64,.71,iron)
    beam('Sway brace',(-14.,s*7.4,11.),(-2.,s*7.4,2.4),.62,.6,copper)
    for j in range(5):
        block('Subfloor vents',17.52,s*(1.+j*2.1),3.3,.49,1.13,6.97,iron,.083)
trim('Elevator head',-7.,0.,11.2,18.,18.,11.23,iron,1.18)
trim('Press gallery',-7.,0.,20.6,19.12,19.12,4.1,glass,1.64)
trim('Rim',-7.,0.,24.58,20.,20.,1.15,enamel,1.64)
for s in (-1.,1.):
    for x in (-14.,-9.33,-4.66,0.):
        block('Lintel',x,s*9.57,19.29,.51,.63,5.54,copper)
    block('Guide light',-7.,s*9.8,23.65,17.7,.47,.42,opal)
    rail('Dust return',[(-7.,s*6.,25.5),(-7.,s*6.,28.3),(11.,s*6.,28.3),(11.,s*6.,12.7)],.76,metal,10)
    pin('Vertical storage',(11.,s*6.,12.01),(11.,s*6.,20.67),4.03,skin,14)
    for z in (13.7,18.4,20.4):pin('Splice',(11.,s*6.,z),(11.,s*6.,z+.47),4.22,copper,14)
    block('Boot',-16.2,s*3.3,12.,1.96,.7,5.71,flax)
block('Inlet',-16.32,0.,17.15,1.98,7.25,.71,flax)
close()

part('RoadBend')
# Reflectors use the head of a knee-high battered marker, clear of the road.
trim('Concrete heel',0.,0.,-.64,.72,.54,.92,slab,.12)
section('Cast post',[(-.21,.15),(.21,.15),(.19,1.46),(-.17,1.31)],-.156,.156,enamel,.023)
for s in (-1.,1.):
    block('Pocket',s*.163,0.,.86,.046,.36,.32,iron,.016)
    block('Reflecting face',s*.183,0.,.94,.033,.272,.19,opal if s==1 else copper,.012)
close()

part('RoadFeeder')
# Galvanised service standards on a concrete plinth. The lamp branches
# clear a loaded consignment by more than two metres.
trim('Haunch',0.,0.,-.72,1.52,1.32,1.08,slab,.23)
trim('Breaker box',0.,0.,.29,.85,.94,1.75,teal,.11)
trim('Latch',.01,.47,.66,.47,.18,1.22,metal,.079)
turned('Tapered mast',(0.,0.,1.82),(0,0,1),[(0.,.31),(.53,.22),(5.7,.16),(6.46,.16)],iron,10)
beam('Bracket',(0.,0.,6.2),(0.,2.51,8.11),.146,.14,copper)
beam('Lamp stem',(0.,-.32,8.1),(0.,3.76,8.1),.34,.23,enamel,.028)
trim('Hood',0.,3.13,7.73,.096+1.,2.21,.42,iron,.31)
trim('Glass',0.,3.1,7.64,.85,1.93,.17,opal,.29)
close()
finish()
