"""Four articulated landing units built in the airframe drawing's metre frame."""
import json
import math
from pathlib import Path
from mathutils import Vector

DRAWING = json.loads(Path(__file__).with_name("Geometry.json").read_text(encoding="utf8"))
GEAR = DRAWING["landingGear"]
Z = Vector((0., 0., 1.))
PAINT = "M_Gear_Enamel"
STEEL = "M_Cockpit_FrameMatte"
ALLOY = "M_Metal_Bare"
CHROME = "M_Metal_Polished"
RUBBER = "M_Shoe_Rubber"
HEAT = "M_Engine_Heat"

def stations():
    for index, (trunnion_x, shoe_x) in enumerate(zip(DRAWING["gearX"], (GEAR["aftPadX"], GEAR["nosePadX"]))):
        for side, side_name in ((1., "Port"), (-1., "Starboard")):
            name = ("Aft" if index == 0 else "Nose") + side_name
            pivot = Vector((trunnion_x, side*(GEAR["frontPivotY"] if index else DRAWING["gearY"]), GEAR["trunnionZ"]))
            ankle = Vector((shoe_x, side*(GEAR["frontPadY"] if index else GEAR["padY"]), GEAR["ankleZ"]))
            yield name, pivot, ankle

def round_pad(kit, lower, ankle):
    radius = GEAR["padRadius"]
    ground = GEAR["toePlane"]
    axis = Vector((ankle.x, ankle.y, 0.))
    def disc(label, z, rt, h, rb, finish):
        lower.append(kit.tube(label, axis+Z*z, axis+Z*(z+h), rb, finish, end_radius=rt, sides=64))
    disc("Replaceable rubber sole",ground,radius-.005,.037,radius-.013,RUBBER)
    disc("Forged circular landing pad",ground+.036,radius,.042,radius,ALLOY)
    disc("Pad crown",ground+.078,.240,.043,radius-.012,PAINT)
    disc("Ankle pedestal",ground+.119,.170,.060,.235,STEEL)
    disc("Gimbal cup",ground+.175,.122,.032,.167,ALLOY)
    disc("Swivel boot",ground+.205,.089,.083,.118,RUBBER)
    for i in range(3):
        lower.append(kit.ring("Bellows fold",axis+Z*(ground+.214+.020*i),Z,.116-.008*i,.009,RUBBER,32))
    disc("Ball race",ground+.278,.078,.033,.089,STEEL)
    # Concentric rubber lands leave radial escape paths at the edge.
    for r in (.195,.352,.491):
        lower.append(kit.ring("Pressed sole land",axis+Z*(ground+.0095),Z,r,.0095,RUBBER,48))
    lower.append(kit.ring("Sole bead",axis+Z*(ground+.032),Z,radius-.005,.004,STEEL,64))
    lower.append(kit.ring("Swaged shoe edge",axis+Z*(ground+.069),Z,radius-.005,.005,ALLOY,64))
    for n in range(16):
        angle = n*math.tau/16.
        v = Vector((math.cos(angle),math.sin(angle),0.))
        cross = Vector((-v.y,v.x,0.))
        lug = axis+v*(radius-.038)+Z*(ground+.083)
        lower.append(kit.tube("Captive shoe stud",lug,lug+Z*.009,.013,STEEL,sides=6))
        if n%2==0:
            a=axis+v*.167+Z*(ground+.169)
            b=axis+v*(radius-.055)+Z*(ground+.084)
            vertices=[a-cross*.010,a+cross*.010,b+cross*.010,b-cross*.010,
                      Vector((a.x,a.y,ground+.101))-cross*.010,Vector((a.x,a.y,ground+.101))+cross*.010]
            faces=[(0,3,2,1),(0,4,3),(1,2,5),(5,2,3,4),(0,1,5,4)]
            lower.append(kit.mesh("Pressed radial load rib",vertices,faces,[ALLOY],wear=.45))
        else:
            for off in (-.026,0.,.026):
                u=axis+v*(radius-.105)+cross*off+Z*(ground+.102)
                lower.append(kit.beam("Drainage channel",u-v*.031,u+v*.031,.009,.004,STEEL,.002))

def build_leg(kit, pivot, ankle, separate_pad=False):
    upper, lower = [], []
    # Keep the registered mounting and pad datums. The exterior journal
    # sits on the lower track, and the pitch bearing on top of the boot.
    aft=pivot.x<0
    pivot=Vector((-5.35 if aft else 1.75, math.copysign(1.16 if aft else 1.10,pivot.y),-1.16))
    ankle=Vector((ankle.x,ankle.y,-1.89))
    delta = ankle-pivot
    length = delta.length
    axis = delta.normalized()
    transverse=Vector((0.,1.,0.))
    transverse=(transverse-axis*axis.dot(transverse)).normalized()
    radial=transverse.cross(axis).normalized()
    def at(t,lat=0.,back=0.):
        return pivot+delta*t+transverse*lat+radial*back
    def ram(parts,label,t0,t1,r0,r1,finish,lat=0.,back=0.):
        parts.append(kit.tube(label,at(t0,lat,back),at(t1,lat,back),r0,finish,end_radius=r1,sides=40))
    def collar(parts,label,t,radius,wall,finish):
        parts.append(kit.ring(label,at(t),axis,radius,wall,finish,48))
    def pin(parts,label,centre,halfwidth,radius):
        parts.append(kit.tube(label,centre-transverse*halfwidth,centre+transverse*halfwidth,radius,ALLOY,sides=32))
        for sign in (-1.,1.):
            a=centre+transverse*(sign*halfwidth)
            parts.append(kit.tube("Hardened trunnion nut",a,a+transverse*(sign*.014),radius*.75,STEEL,sides=6))
    pin(upper,"Upper splay trunnion",pivot,.196,.093)
    ram(upper,"Flared upper forging",.0,.126,.147,.142,PAINT)
    ram(upper,"Stationary polished ram",.118,.521,.105,.103,CHROME)
    collar(upper,"Cylinder base ring",.126,.137,.011,ALLOY)
    # Grease lines run along the fixed fork, clear of the outer sliding tube.
    for sign in (-1.,1.):
        bush=at(.105,sign*.137)
        upper.append(kit.beam("Trunnion clevis",pivot+transverse*(sign*.162),bush,.077,.051,PAINT,.013))
        a=at(.046,sign*.153,-.044)
        b=at(.119,sign*.134,-.061)
        upper.append(kit.tube("Return line",a,b,.014,HEAT,sides=12))
        upper.append(kit.tube("Ferrule",a,a.lerp(b,.32),.019,ALLOY,sides=6))
        pin(upper,"Clevis anchor",b,.014,.017)
    for t in (.163,.37,.492):
        collar(upper,"Polished wear limit",t,.105,.002,STEEL)
    ram(lower,"Gland sleeve",.534,.569,.145,.153,ALLOY)
    ram(lower,"Main oleo barrel",.569,.865,.153,.115,PAINT)
    ram(lower,"Axle end taper",.865,.968,.115,.061,ALLOY)
    ram(lower,"Barrel wiper",.512,.536,.114,.145,RUBBER)
    collar(lower,"Dust lip",.515,.118,.004,RUBBER)
    for t,r in ((.606,.151),(.785,.131)):
        ram(lower,"Cylinder restraint band",t-.007,t+.007,r+.004,r+.003,STEEL)
        for s in (-1,1):
            p=at(t,s*r)
            lower.append(kit.tube("Split clamp stud",p,p+transverse*(s*.012),.012,ALLOY,sides=6))
    for t,r in ((.55,.151),(.57,.154),(.81,.130),(.865,.114)):
        collar(lower,"Rolled barrel hoop",t,r,.009,ALLOY)
    for sign in (-1.,1.):
        start=at(.915,sign*.093);end=ankle+transverse*(sign*.097)
        lower.append(kit.beam("Ankle fork cheek",start,end,.099,.052,PAINT,.014))
        a=at(.67,sign*.141,-.113);b=at(.84,sign*.133,-.105)
        lower.append(kit.tube("Rebound gaiter core",a,b,.031,RUBBER,sides=20))
        for j in range(11):
            p=a.lerp(b,j/10.)
            lower.append(kit.ring("Rebound gaiter convolution",p,b-a,.032,.0054,RUBBER,20))
        for t in (.585,.788):
            point=at(t,sign*.130,.082)
            lower.append(kit.tube("Guard plate lock screw",point,point+transverse*sign*.016,.012,ALLOY,sides=8))
    pin(lower,"Foot pitch bearing",ankle,.158,.073)
    pad=[]
    round_pad(kit,pad,ankle)
    if separate_pad:return upper,lower,pad
    lower.extend(pad)
    return upper, lower

def stroke_hulls(pivot, ankle):
    axis=(ankle-pivot).normalized()
    cross=axis.cross(Z).normalized()
    normal=axis.cross(cross).normalized()
    strut=[]
    for t,r in ((.12,.173),(.78,.16),(1.,.13)):
        center=pivot.lerp(ankle,t)
        for j in range(12):
            a=math.tau*j/12
            strut.append(center+r*(cross*math.cos(a)+normal*math.sin(a)))
    shoe=[]
    for z,r in ((GEAR["toePlane"],GEAR["padRadius"]-.016),(GEAR["toePlane"]+.081,GEAR["padRadius"]),(GEAR["toePlane"]+.145,.202)):
        for j in range(16):
            a=math.tau*j/16
            shoe.append((ankle.x+r*math.cos(a),ankle.y+r*math.sin(a),z))
    return strut,shoe

