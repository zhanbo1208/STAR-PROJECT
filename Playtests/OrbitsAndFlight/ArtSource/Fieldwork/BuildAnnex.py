"""Meridian exchange sidings. +Y is the town-facing (-Y in project) loading wall.
Individual roofing systems share the same 98 x 59 m foundations.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *

begin('Annex')
slab,iron,lag,paint='CastAggregate','MillSteel','CeramicLagging','ServiceIvory'
mill,clay,warning='GalleryTeal','OxidePrimer','CraneOchre'
glass,metal,black='WiredPane','BrushedNickel','WindowGasket'
slot(glass,'/Game/Survey/Port/M_Glass',(.054,.104,.127))

def block(label,x,y,z,w,d,h,mat,f=0.):
    box(label,(x,y,z+h*.5),(w,d,h),mat,f)
def deck(name,x,y,z,w,d,h,r,mat):
    sheet(name,[(x+u,y+v) for u,v in rounded(w,d,r,2)],z,z+h,mat)
def tank(label,x,y,r,h,key,base=.38):
    pin('Heel',(x,y,base-.34),(x,y,base+.46),r*1.067,slab,20)
    turned(label,(x,y,base),(0,0,1),[(.28,r*.966),(.52,r),(h-1.,r),(h-.5,r*.94),(h-.23,r*.78),(h,r*.32)],key,20)
    pin('Thermal seam',(x,y,base+h*.718),(x,y,base+h*.782),r+.024,clay,20)
    pin('Access collar',(x,y,h+base-.17),(x,y,h+base+.36),.93,iron,12)
    pin('Cap',(x,y,h+base+.33),(x,y,h+base+.57),1.06,paint,12)
def dock(x,y,top=6.1,width=7.2):
    # Deep roller guides protect both jambs. The head is open to a projecting shade.
    block('Threshold',x,y+.92,.29,width+1.65,2.5,.28,slab)
    block('Recess',x,y,.41,width+.8,.42,top+.43,iron)
    block('Service door',x,y+.32,.47,width,.34,top-.36,mill)
    for k in range(4):block('Panel lap',x,y+.5,1.+k*top*.215,width,.18,.12,metal)
    for s in (-1,1):
        a=x+s*(width*.5+.31)
        block('Return',a,y+.82,.4,.76,1.81,top+.64,slab)
        block('Corner guard',a,y+1.66,.41,.47,.45,1.58,warning,.058)
        beam('Shade hanger',(a,y+3.43,top+1.),(a,y+.41,top+2.78),.14,.18,iron)
    block('Shade',x,y+1.92,top+.86,width+2.03,3.85,.28,paint,.042)
def cooler(x,y,z,width,side):
    block('Plenum',x,y,z,width,1.8,3.57,iron)
    for k in range(5):
        beam('South louvre',(x-width*.48,y+side*.91,z+.37+k*.692),
             (x+width*.48,y+side*.91,z+.37+k*.692),.55,.16,metal)
    for s in (-1,1):
        block('Deep cheek',x+s*width*.5,y+side*.26,z,.21,1.72,3.65,lag)
def truss(x,y,z,span,h):
    block('Runner',x,y,z,span,.39,.61,iron)
    for i in range(8):
        beam('Panel point',(x-span*.5+i*span/8,y,z+h*(i%2)),
             (x-span*.5+(i+1)*span/8,y,z+h*(1-i%2)),.28,.28,clay)
    block('Top flange',x,y,z+h-.14,span,.47,.34,iron)

part('PressureWorks')
deck('In situ footing',0.,0.,-4.,98.,58.,4.41,3.,slab)
# Pair of small exchange halls, sharing a pipe alley with three pressure drums.
deck('Cooled store',-17.,-3.,.32,61.4,47.,10.8,3.33,mill)
deck('Coaming',-17.,-3.,10.97,62.27,48.24,1.0,3.63,clay)
for x in (-36.,-17.,2.):
    dock(x,20.47)
    for side in (-1,1):block('Shift office',x+side*4.21,20.5,8.96,7.33,.41,1.59,glass)
for x in (-42.,-25.,-8.,8.):
    cooler(x,-26.46,3.04,8.,-1.)
# Deep-pitched clerestory along the protected side of the roof.
block('Sloped attic',-20.,-5.,11.81,55.,29.,2.83,iron)
block('Roof light',-20.,9.43,12.14,54.81,.54,3.76,glass)
for x in (-47.25,-38.15,-29.05,-19.95,-10.85,-1.75,7.35):
    beam('Spine rafter',(x,-20.,12.),(x,10.,16.28),.42,.61,paint)
    block('Clerestory mullion',x,9.8,11.75,.54,.75,4.78,paint)
for j in range(6):
    x=-42.7+j*9.1
    beam('Cold bank',(x,-20.,12.32),(x,10.,16.67),8.98,.49,mill if j in (0,4) else lag)
for y,h in ((-17.,19.3),(0.,24.27),(17.,21.2)):
    tank('Pressure drum',33.,y,7.81,h,lag if y else paint)
    rail('Receiver line',[(33.,y,h+.82),(33.,y,h+2.03),(20.13,y,h+2.03),(20.13,y,11.34),(11.42,y,10.13)],.41,metal)
    block('Pipeline post',20.17,y,.32,.84,1.51,10.47,iron)
    block('Shoe',20.17,y,10.8,2.2,2.4,.42,warning)
rail('Supply header',[(10.,-22.,4.37),(45.,-22.,4.37),(45.,20.,4.37),(33.,20.,4.37)],.58,mill)
for y in (-19.,-10.,0.,10.,19.):
    pin('Expansion ring',(45.,y-.265,4.37),(45.,y+.265,4.37),.76,metal)
    block('Grid line',45.,y,.36,.66,.75,3.53,clay)
close()

part('TransferWorks')
deck('Anchored pad',0.,0.,-4.,98.,58.,4.44,2.12,slab)
# High drying kiln and an open, parallel exchange way. The left and right
# volumes leave a sheltered through route beneath the orange transfer bridge.
deck('Equipment court',-27.,-6.8,.36,42.,43.,12.88,2.4,mill)
deck('Crush store',24.,2.,.37,41.,43.,8.73,1.2,iron)
deck('Seal',24.,2.,8.73,42.6,44.2,1.16,1.32,lag)
for x in (12.,24.,36.):dock(x,23.5,5.27,7.44)
for x in (-39.,-23.):dock(x,14.65,7.18,9.61)
for x in (-42.,-30.,-18.):
    cooler(x,-27.97,3.6,8.,-1.)
    pin('Steam riser',(x,-25.61,12.),(x,-25.61,17.2),1.,metal)
    pin('Bonnet',(x,-25.61,16.81),(x,-25.61,17.52),1.31,iron)
for y in (-22.,-10.,2.,14.):
    for u in (-46.7,-7.66):
        block('Aisle column',u,y,.28,1.36,1.38,17.31,paint)
    truss(-27.,y,13.26,39.,4.)
for j in range(3):
    y=-16.+12.*j
    block('Filter mesh',-27.,y,17.45,41.,11.85,.57,mill)
    block('Hopper',-27.,y,18.,34.,6.,1.35,iron)
    for i in range(6):block('Chimney band',-41.+i*5.6,y,19.3,4.77,5.36,.27,lag)
for y in (-16.,-9.,-2.,5.,12.,19.):
    block('Side return',44.8,y,.29,.97,1.,9.52,paint)
    block('Gallery',44.63,y,5.44,.34,6.71,2.06,glass)
block('Accumulator',21.,-7.,9.13,13.,15.,12.64,clay,.33)
block('Vent band',21.,-7.,21.73,12.5,14.16,2.42,glass)
block('Head plate',21.,-7.,24.13,14.74,16.3,.51,lag)
for y in (-11.31,-3.17):
    beam('Sheet transfer',(-7.66,y,15.73),(19.,y,20.3),7.65,2.61,clay)
    for s in (-1,1):beam('Hinged roof',(-7.66,y+s*3.27,17.11),(19.,y+s*3.27,21.68),.48,.7,paint)
close()

part('DryCooler')
deck('Edge kerb',0.,0.,-.21,29.,17.,.37,.62,slab)
for x in (-9.,0.,9.):
    for y in (-5.7,5.7):block('Foot',x,y,0.,1.78,1.48,2.13,iron)
    pin('Fan body',(x,0.,2.1),(x,0.,5.82),4.27,mill,16)
    pin('Inlet',(x,0.,5.78),(x,0.,6.4),4.02,lag,16)
    pin('Airway',(x,0.,6.37),(x,0.,6.42),3.58,iron,16)
    pin('Fan nose',(x,0.,6.39),(x,0.,6.78),1.26,metal,12)
    for t in range(6):
        a=t*pi/3
        beam('Keeper',(x+3.88*cos(a),3.88*sin(a),6.5),(x,0.,6.5),.18,.15,lag)
    for s in (-1,1):
        beam('Coil',(x-3.94,s*4.,5.72),(x-3.94,s*6.,2.11),.51,.71,slab)
        beam('Coil',(x+3.94,s*4.,5.72),(x+3.94,s*6.,2.11),.51,.71,slab)
        beam('Radiator',(x,s*4.,5.72),(x,s*6.,2.11),7.82,.39,iron)
block('Process skid',0.,0.,2.,27.,12.5,.43,lag)
for side in (-1,1):
    rail('Flow return',[(-11.31,side*5.,2.42),(-11.31,side*7.,1.43),(11.33,side*7.,1.43),(11.33,side*5.,2.42)],.46,clay)
    for x in (-9.,0.,9.):block('Shoe',x,side*7.,.12,.44,.91,1.,slab)
close()

part('SenderBay')
deck('Apron',0.,0.,-.24,55.,16.,.38,1.57,slab)
for x in (-24.,-12.,0.,12.,24.):
    for s in (-1,1):
        block('Bridge foot',x,s*6.,.12,1.24,1.24,.88,slab)
        block('Post',x,s*6.,.62,.64,.64,8.53,iron)
        beam('Cantilever', (x,s*6.,6.7),(x,s*3.6,9.21),.36,.45,clay)
    beam('Lift', (x,-7.,8.83),(x,7.,8.83),.7,.71,clay)
for side in (-1,1):
    block('Transom',0.,side*6.,8.28,52.,.49,.64,iron)
for j,col in enumerate((clay,lag,mill,mill,clay,paint,lag)):
    x=-21.+7.*j
    block('Header box',x,0.,9.15,6.93,14.4,.91,mill if j>3 else lag)
    block('Lantern',x,2.,10.,6.2,6.74,.58,glass)
    if j in (2,4):continue
    for k in range(1+(j in (1,6))):
        z=.18+k*2.91
        block('Carrier',x,.37,z,6.,10.4,2.81,col if not k else mill,.074)
        for side in (-1,1):
            for e in (-1,1):
                block('Keeper',x+e*2.74,.37+side*5.22,z,.28,.24,2.91,metal)
            block('Closure',x,.37+side*5.31,z+.39,4.82,.31,2.01,iron)
            for dx in (-1.07,1.07):block('Clasp',x+dx,.37+side*5.53,z+.21,.15,.18,2.43,warning)
close()

part('CoolingCourt')
deck('Grade slab',0.,0.,-.34,45.,18.,.48,2.1,slab)
for i,x in enumerate((-14.4,0.,14.4)):
    tank('Vacuum jacket',x,0.,6.31,14.81 if i!=1 else 19.41,mill if i!=1 else lag,.153)
    rail('Draw pipe',[(x,5.,7.),(x,7.6,6.41),(x,7.6,1.65)],.33,metal)
rail('Glycol loop',[(-14.4,4.,1.68),(-14.4,7.6,1.68),(14.4,7.6,1.68),(14.4,4.,1.68)],.5,iron)
for x in (-18.,-7.,7.,18.):
    block('Service chase',x,-5.,.11,1.89,7.33,4.37,slab)
    block('Switch box',x,-6.,4.11,2.41,3.11,2.66,clay)
rail('Relief line',[(-18.,-6.,5.),(-18.,-7.37,7.46),(18.,-7.37,7.46),(18.,-6.,5.)],.32,paint)
close()
finish()
