"""Build the Meridian common-room lighting and furniture with the station fabrication kit."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from MeridianMeshParts import bar, export, plate, section, solid, DARK, PEARL, SEAT, STEEL, TRIM, WARM, WHITE

# An open, double-ended waiting bay. The folded outer legs carry the canopy
# and the seat pan. Its upright side faces away from the passenger aisle.
for x in (-1.88, 1.88):
    plate(x, .18, .10, .52, 1.35, .20, DARK, .13)
    section(x-.15, x+.15, [(-.46,.17),(.70,.17),(.70,2.58),(.45,3.20),
            (-.57,3.48),(-.64,3.26),(.17,2.91),(.36,2.48),(.36,.65),(-.43,.45)], PEARL)
    section(x-.16, x+.16, [(.35,.98),(.35,2.32),(.30,2.32),(.30,.98)], DARK)
    section(x-.080, x+.080, [(.29,1.07),(.29,2.17),(.28,2.17),(.28,1.07)], TRIM)
plate(0, -.02, .37, 4.0, .91, .19, DARK, .15)
for x in (-1.32,-.44,.44,1.32):
    plate(x,-.12,.52,.84,.74,.16,SEAT,.13)
    section(x-.40,x+.40,[(.17,.55),(.34,.55),(.49,1.06),(.43,1.16),(.29,1.12)],SEAT)
for x in (-1.77,-.01,1.77):
    bar((x,.27,.46),(x,.23,.79),.046,STEEL)
    bar((x,.23,.79),(x,-.32,.79),.052,STEEL)
plate(0,-.06,3.37,4.28,1.58,.25,PEARL,.23)
plate(0,-.06,3.222,3.95,1.34,.081,DARK,.15)
for x in (-1.14,0,1.14):
    plate(x,-.34,3.166,1.02,.46,.052,WHITE,.10)
plate(0,-.853,3.38,3.82,.032,.052,TRIM,.011)
export("SM_CivicSeatLight",[((-2.02,-.50,0),(2.02,.68,.60)),
       ((-2.03,.31,.60),(-1.72,.72,2.63)),((1.72,.31,.60),(2.03,.72,2.63)),
       ((-2.1,-.84,3.18),(2.1,.75,3.49))])

# Recessed ceiling unit. Its origin is the mounting face and the light
# source sits just below the diffuser; the half shell is visible from below.
plate(0,0,-.055,3.02,.98,.11,DARK,.15)
plate(0,0,-.15,2.88,.85,.14,PEARL,.14)
plate(0,0,-.222,2.66,.65,.064,DARK,.11)
for x in (-.81,0,.81):
    plate(x,0,-.264,.735,.36,.050,WHITE,.065)
for x in (-1.31,1.31):
    plate(x,0,-.25,.085,.44,.046,STEEL,.024)
plate(0,-.408,-.164,2.42,.035,.044,WARM,.013)
export("SM_CivicLightCassette")

# A free-standing transverse portal. Recess the lit inserts between forward and
# rear ceramic faces. The structural feet sit outside the clear walking width.
def web(profile, near, far, finish):
    solid([[(x,y,z) for x,z in profile] for y in (near,far)],finish)

for side in (-1,1):
    def upright(profile, near, far, finish):
        web([(side*x,z) for x,z in profile],near,far,finish)
    plate(side*4.08,0,.09,.75,.96,.18,DARK,.12)
    upright([(3.84,.15),(4.31,.15),(4.31,3.3),(3.02,4.75),
             (2.53,4.75),(3.84,3.12)],-.32,.32,PEARL)
    for face in (-1,1):
        y=face*.33
        upright([(3.98,.44),(4.18,.44),(4.18,3.23),(3.18,4.34),
                 (3.05,4.34),(3.98,3.13)],y,y+face*.045,DARK)
        upright([(4.015,1.14),(4.075,1.14),(4.075,3.18),(3.37,3.96),
                 (3.29,3.96),(4.015,3.14)],y+face*.045,y+face*.057,TRIM)
    plate(side*4.08,0,.36,.51,.71,.29,STEEL,.055)
plate(0,0,4.62,5.63,.71,.31,PEARL,.15)
plate(0,0,4.43,5.38,.59,.10,DARK,.10)
for x in (-1.86,0,1.86):
    plate(x,0,4.368,1.35,.24,.036,WHITE,.075)
export("SM_CivicGalleryRib",[((-4.32,-.32,0),(-3.83,.32,3.18)),((3.83,-.32,0),(4.32,.32,3.18)),
       ((-3.14,-.31,4.40),(3.14,.31,4.78))])
