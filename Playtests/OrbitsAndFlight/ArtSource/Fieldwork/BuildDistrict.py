"""Meridian. Public workshops, roof plant, freight slips and residential court infill.
The south-facing loading wall in Blender is positive Y. Each structural grid is in metres.
"""
from pathlib import Path
import sys,math
sys.path.insert(0,str(Path(__file__).resolve().parent))
sys.dont_write_bytecode=True
from Workshop import *

begin('District')
teal='GalleryTeal'
cream='ServiceIvory'
roof='CeramicLagging'
steel='MillSteel'
sill='CastAggregate'
ochre='CraneOchre'
rust='OxidePrimer'
alloy='BrushedNickel'
rubber='WindowGasket'
glass='BottleGlass'
lamp='CanalLight'
slot(glass,'/Game/Survey/Port/M_Glass',(.057,.138,.142))
slot(lamp,'/Game/Survey/Port/M_AmberLight',(.97,.61,.224))

def panel(name,x,y,z,w,d,h,mat,edge=0.):
    box(name,(x,y,z+h*.5),(w,d,h),mat,edge)
def pod(name,x,y,z,w,d,h,mat,e=.12):
    # Rounded corners on rolled enclosures, with folded rather than razor-thin edges.
    poly=[(x+u,y+v) for u,v in rounded(w,d,min(e,w*.33,d*.33),2)]
    sheet(name,poly,z,z+h,mat)
def sidewall(xs,side,start,head,tone):
    for i,x in enumerate(xs):
        if (i in (1,2,5,6)) and side==1:
            panel('Loading recess',x,side*27.97,start,10.1,.43,8.96,steel)
            panel('Folded blue door',x,side*28.21,start,8.9,.17,8.5,teal)
            for j in range(6):
                panel('Shutter seams',x,side*28.31,start+1.11+j*1.27,8.87,.095,.19,steel)
            for sign in (-1,1):
                panel('Dock upright',x+sign*4.6,side*28.6,start,.46,1.1,8.92,cream,.072)
                panel('Rub rail',x+sign*4.6,side*29.12,start,.55,.35,2.09,ochre,.062)
            panel('Apron buffer',x,side*29.,start-.22,9.,2.,.27,sill)
            panel('Projecting dock beam',x,side*30.93,start+8.78,12.6,6.39,.52,steel,.056)
            panel('Wind return',x,side*34.15,start+8.88,12.44,.16,.71,ochre,.052)
            for dx in (-4.1,4.1):
                beam('Tension stay',(x+dx,side*28.4,start+12.),(x+dx,side*33.5,start+9.01),.19,.24,steel)
        else:
            panel('External casing',x,side*28.01,start,11.88,.36,head-start,tone)
            if i%3!=1:
                panel('Recessed strip',x,side*28.23,head-4.24,10.08,.28,2.68,glass)
                panel('Deep sill',x,side*28.4,head-4.43,10.6,.86,.28,cream)
                for dx in (-2.7,0.,2.7):
                    panel('Light division',x+dx,side*28.42,head-4.24,.21,.18,2.72,steel)
        panel('Eave truss seat',x,side*28.21,head-.28,12.,.97,.55,steel)
    for x in range(-48,49,12):
        panel('Frame legs',x,side*28.33,-.67,.64,1.08,head+1.61,steel)
        panel('Concrete slip',x,side*28.37,-1.11,1.43,1.75,2.09,sill,.1)
    for x in (-47.45,23.39):
        pin('Drain line',(x,side*28.9,.06),(x,side*28.9,head+.36),.21,cream,8)
        for z in (1.41,7.36,head-1.2):
            panel('Pipe cleat',x,side*28.84,z,.65,.61,.21,steel)
def frame(tone):
    panel('Grade beam',0,0,-3.,98.,56.,3.58,sill,.14)
    panel('Insulated wall',0,0,.5,96.,55.8,13.8,tone,.19)
    for s in (-1,1):
        sidewall(range(-42,43,12),s,.47,14.3,tone)
        panel('End glazing',s*48.16,0,8.69,.71,54.,4.7,glass)
        for j in range(-4,5):
            panel('End return',s*48.4,j*6.,.49,1.67,.62,14.,cream)
        for y in (-18.,17.):
            panel('Plant housing',s*49.,y,.47,3.1,9.21,4.15,steel,.11)
            for i in range(4):
                panel('Louvre',s*50.58,y,1.48+i*.44,.22,7.72,.23,teal)
        if s>0:
            pod('Gantry control',49.,-4.,.41,6.52,12.,8.34,cream,.58)
            panel('Overlook',52.23,-4.,4.69,.41,10.56,2.91,glass)
            panel('Eyebrow',52.27,-4.,7.55,2.13,11.6,.35,steel)

# Datum 100 by 60, eaves 14.3. The northlight trusses admit low-angle skylight.
part('CoreSortingHall')
frame(teal)
for j in range(4):
    a=-28.6+j*14.3
    section('Northlight truss',[(a,14.24),(a+14.32,14.24),(a+14.32,19.1),(a+13.1,19.1),(a,14.64)],-48.4,48.4,steel)
    panel('Wired vertical glass',0,a+14.33,15.16,93.56,.3,3.55,glass)
    beam('Weather roof',(0,a,14.72),(0,a+13.41,19.26),98.,.43,cream if j in (1,3) else roof)
    panel('Folded ridge',0,a+13.98,18.96,98.6,1.83,.62,teal)
    for x in (-45,-30,-15,0,15,30,45):
        panel('Reveal',x,a+14.53,14.81,.25,.32,4.18,steel)
        beam('Standing seam',(x,a,14.92),(x,a+13.32,19.49),.13,.17,steel)
    for x in (34.,24.):
        pod('Lab exhaust',x,a+6.,16.22,8.04,4.8,2.6,steel)
        panel('Filter cassette',x,a+6.,18.71,7.11,4.16,.31,teal)
        for u in (-2.,0.,2.):
            panel('Raised seam',x+u,a+6.,18.97,.14,4.28,.18,cream)
close()

part('TransferHangar')
frame(rust)
def vault(y):return 14.15+9.8*math.sqrt(max(0.,1.-(y/28.71)**2))
curve=[(28.54*math.cos(i*pi/18),vault(28.54*math.cos(i*pi/18))) for i in range(19)]
section('Arched shell',[(28.54,14.05)]+curve+[(-28.54,14.05)],-48.54,48.54,roof)
for x in (-47.95,-35.94,-23.93,-11.92,0.,11.92,23.93,35.94,47.95):
    for (a,za),(b,zb) in zip(curve[:-1],curve[1:]):
        beam('Composite vault hoop',(x,a,za+.099),(x,b,zb+.099),.44,.38,steel)
for s in (-1,1):
    panel('Spine shoulders',0,s*4.,23.6,94.,.69,.85,rust)
    for i,x in enumerate(range(-42,43,12)):
        panel('Glazed ridge light',x,0.,23.92,10.45,7.6,.62,glass if i%4!=0 else teal)
        panel('Shutter crosshead',x,0.,24.44,.28,7.95,.21,steel)
    panel('Endwall return',48.65*s,0,13.9,.56,53.,1.8,teal)
    for y in (-17.,-9.,0.,9.,17.):
        panel('Exhaust grille',48.71*s,y,15.62,.37,6.2,3.17,steel)
        for z in (16.15,17.17,18.19):
            panel('End baffle',48.91*s,y,z,.43,6.26,.22,cream)
close()
# A wind-sheltered common roof with louvred service core and paired solar awnings.
part('SunCourt')
pod('Weather curb',0,0,-.12,35.75,43.66,.88,sill,2.8)
pod('Terrace',0,0,.73,34.38,42.21,.41,teal,2.43)
for s in (-1,1):
    panel('Roof upstand',17.12*s,0,.99,.44,36.9,.71,cream)
    panel('End cap',0,s*20.98,.94,29.7,.49,.61,cream)
    for t in (-1,1):
        beam('Corner guard',(14.68*t,20.94*s,1.34),(17.11*t,18.25*s,1.34),.49,.63,cream)
    panel('West trellis',s*11.,-3.8,1.13,8.,27.55,.42,sill)
    for j in range(4):
        y=-14.+j*6.81
        panel('Planting trough',s*11.,y,1.5,6.8,4.3,1.18,rust)
        panel('Canopy bed',s*11.,y,2.55,6.18,3.71,.29,steel)
        for d in (-3.4,3.4):
            panel('Support',s*11.+d,y,1.21,.25,.41,3.62,cream)
        beam('Panel tray',(s*11.,y-2.95,4.11),(s*11.,y+2.63,5.33),9.31,.34,steel)
        for dx in (-2.19,2.19):
            beam('Photovoltaic strip',(s*11.+dx,y-2.76,4.34),(s*11.+dx,y+2.46,5.49),4.18,.14,glass)
    pod('Exhaust trunk',s*8.,14.,1.03,8.4,9.,3.16,cream,.68)
    pin('Roof turbine',(s*8.,14.,4.16),(s*8.,14.,4.57),3.12,steel,12)
    for j in range(-2,3):
        panel('Fan guard',s*8.+j*1.08,14.,4.55,.26,5.7-abs(j)*.62,.18,teal)
pod('Atrium monitor',0.,4.,1.03,10.21,19.,4.71,glass,.89)
pod('Lantern cornice',0.,4.,5.6,10.97,19.7,.82,cream,1.05)
for j in range(-2,3):
    panel('Top light',0.,4.+j*3.63,6.37,8.92,2.24,.39,steel)
close()

part('WeatherSpire')
pod('Drip cap',0,0,-.17,35.3,43.6,1.41,cream,3.62)
pod('Mechanical access',0,0,1.16,31.6,40.8,5.37,teal,4.61)
for end in (-1.,1.):
    for z in (2.21,3.45,4.69):
        panel('Cross vent',0.,end*20.32,z,19.13,.44,.59,steel)
    for x in (-12.,12.):
        beam('Lantern brace',(x,end*17.87,5.91),(x*.61,end*7.14,16.72),1.14,1.29,cream)
turned('Wind tower',(0,0,6.1),(0,0,1),[(0,14.),(4.6,14.),(7.33,11.6),(14.3,11.6),(18.,8.85),(20.,8.85)],glass,12)
for z,w in [(6.36,14.61),(10.71,14.61),(13.67,12.15),(19.94,12.35),(24.17,9.73),(26.15,9.73)]:
    pin('Instrument gallery',(0,0,z),(0,0,z+.61),w,cream if z<23 else rust,12)
for j in range(8):
    a=tau*j/8
    beam('Raked fluting',(14.*cos(a),14.*sin(a),7.11),(8.7*cos(a),8.7*sin(a),25.84),.62,.73,cream)
pin('Observation hatch',(0,0,26.65),(0,0,27.66),5.51,teal,12)
for x,y,h in ((0.,-2.,12.7),(3.,0.,8.65),(-2.,4.,5.3)):
    turned('Anemometry mount',(x,y,27.),(0,0,1),[(0,.86),(.9,.86),(2.42,.44),(h,.21)],steel,8)
close()

# Shallow plinth seats each tall frontage across the measured gradient. Doors at x=+3.
part('CourtStep')
pod('Skirt',0,0,-3.,35.68,43.64,3.44,sill,2.13)
for s in (-1,1):
    for j in range(3):
        panel('Granite tread',3.,s*(22.39-.33*j),-.97,5.69,.39,1.09+.2*j,cream)
    for dx in (-2.84,2.84):
        panel('Cheek',3.+dx,s*22.01,-1.,.28,1.39,1.62,teal)
    for t in (-1,1):
        panel('Expansion recess',t*17.83,s*10.,-.32,.11,18.75,.33,steel)
close()

part('FreightSlip')
# Long double gantry over a twenty-metre freight apron. Clear underside at 7.8 m.
panel('Inlaid crossing',0.,0.,-.185,57.38,16.2,.31,sill)
for s in (-1,1):
    panel('Rubber track',0.,s*6.,.107,55.72,.644,.071,steel)
    for t in (-1,1):
        x=17.*t
        panel('Runner',x,s*6.,.143,6.4,1.37,.91,teal,.078)
        for q in (-1,1):
            beam('Gantry stay',(x+q*2.1,s*6.,.78),(x+q*.61,s*6.,8.81),.66,.83,ochre)
        panel('Bridge cap',x,s*6.,8.4,3.4,1.21,1.01,steel)
        panel('Gantry beam',x,-1.,9.1,1.08,17.85,1.13,ochre)
        panel('Trolley',x,1.16,8.19,2.03,3.72,1.02,steel)
    panel('Service run',0,s*6.,8.33,37.86,1.07,.91,teal)
    for x in (-12.,0.,12.):
        beam('Hanger',(x-5.95,s*6.1,9.25),(x+5.95,s*6.1,8.36),.23,.27,steel)
for x,y,layers in ((-18.,-1.75,2),(-6.,-1.75,1),(13.,1.8,2),(1.,1.8,1),(17.,-1.75,1)):
    for lev in range(layers):
        z=.15+lev*2.49
        pod('Pressure crate',x,y,z,11.76,2.78,2.45,rust if lev else cream,.21)
        for dx in (-5.51,-3.,3.,5.51):
            panel('Corner rails',x+dx,y,z-.024,.21,2.866,2.49,teal)
close()

part('DistrictHeader')
# Three silos mounted on the same shared conveyor foundation.
panel('Filter bed',0.,0.,-1.21,45.32,19.,1.63,sill,.23)
for i,x in enumerate((-14.,0.,14.)):
    h=(18.,23.,14.)[i]
    turned('Vessel shell',(x,0.,0.),(0,0,1),[(.33,6.),(1.1,6.),(1.8,5.78),(h,5.78),(h+.66,5.31),(h+2.,1.46)],cream,20)
    for z in (1.7,h*.62,h-1.71,h-.8):
        pin('Tension course',(x,0.,z),(x,0.,z+.39),5.89,rust if z>h*.5 else steel,20)
    panel('Vertical gauge',x+5.95,0.,1.6,.55,1.16,h-1.58,teal)
    rail('Vapour return',[(x,0.,h+1.81),(x,0.,h+3.32),(x,6.74,h+3.32),(x,7.12,h+2.76),(x,7.12,3.01)],.47,steel)
pin('Header',(-21.,7.12,3.2),(21.,7.12,3.2),.75,teal,12)
for x in (-19.,-9.,9.,19.):
    panel('Pipe seat',x,7.12,.11,.77,2.45,2.91,sill)
close()
finish()
