"""Service bays in the common survey-launch metre frame.

Starboard is -Y here. Each flight rolls onto its own track. The inner rail and
ground shoes stay registered to the old boarding drawing. No physics hulls.
"""
import math
import bmesh
import bpy
from mathutils import Vector

TRIM="M_Hull_Trim"
BASE="M_Hull_Paint"
OXIDE="M_Cockpit_FrameMatte"
BRIGHT="M_Metal_Bare"
RUBBER="M_Shoe_Rubber"
SIGNAL="M_Hull_Accent"
GRIP="M_Safety_Yellow"
X=Vector((1.,0.,0.))
Z=Vector((0.,0.,1.))

def doors(k):
    # Five sliding leaves per well. The 11 mm lip passes underneath its
    # neighbour. Repeated datum and very low relief keep the stack compact.
    parts=[k.box("Rolled shutter blank",(0,0,0),(2.393,.273,.010),TRIM,.004)]
    for x in (-.997,.997):
        parts.append(k.box("Sliding wear strip",(x,0,-.005),(.032,.250,.004),OXIDE,.002))
        parts.append(k.box("Reinforced track end",(x*1.176,0,.005),(.03,.248,.005),BRIGHT,.002))
    parts.append(k.box("Lamella return",(0,-.121,-.0055),(2.313,.016,.005),BRIGHT,.002))
    parts.append(k.box("Folded drainage bead",(0,.096,-.005),(2.191,.011,.004),OXIDE,.002))
    parts.append(k.box("Shutter release shoe",(0,-.102,-.006),(.184,.046,.004),OXIDE,.0018))
    lid=[k.box("Stair cassette lid",(0,-.278,0),(2.962,.548,.022),BASE,.010)]
    for x in (-1.418,-.564,.56,1.418):
        lid.append(k.box("Folded lid web",(x,-.286,.013),(.028,.447,.012),OXIDE,.005))
    for x in (-1.27,1.27):
        lid.append(k.box("Recessed step latch",(x,-.442,-.013),(.165,.041,.012),OXIDE,.005))
        lid.append(k.tube("Lid bearing",(x-.091,-.015,0),(x+.091,-.015,0),.021,OXIDE,sides=18))
    for x,size in ((-1.225,.512),(0.,1.90),(1.225,.512)):
        lid.append(k.box("Door hem",(x,-.070,-.012),(size,.038,.006),OXIDE,.002))
    return {"GearWellDoor":parts,"StairBayDoor":lid}

def barrel(k,name,a,b,centre,r0,r1,finish,slot=False):
    p=Vector(centre)
    verts=[];faces=[]
    for x,r in ((a,r0),(b,r0),(b,r1),(a,r1)):
        for n in range(24):
            w=math.radians(106.+228.*n/23) if slot else math.tau*n/24
            verts.append(p+Vector((x,r*math.cos(w),r*math.sin(w))))
    for j in range(4):
        for n in range(23 if slot else 24):
            m=(n+1)%24;u=j*24;v=(j+1)%4*24
            faces.append((u+n,v+n,v+m,u+m))
    if slot:faces.extend([(0,24,48,72),(95,71,47,23)])
    return k.mesh(name,verts,faces,[finish],wear=.44,smooth=38)

def hinges(k,upper,lower):
    # The overlapping sleeves are hollow. Slide axis 196.5 mm beyond the
    # registered middle origin, between the two adjacent tread noses.
    centre=(0.,-3.1165,-1.26)
    upper.append(barrel(k,"Axial plain bearing",.271,1.437,centre,.022,.028,OXIDE))
    lower.append(k.tube("Traverse spindle",(.270,*centre[1:]),(1.484,*centre[1:]),.020,BRIGHT,sides=24))
    for xx in (.405,1.345):
        end=Vector((xx,-3.1165,-1.26))
        upper.append(k.beam("Upper stringer",(xx,-1.60,-.385),(xx,-3.056,-1.210),.062,.086,BRIGHT,.012))
        upper.append(k.beam("Track cheek",(xx,-3.017,-1.178),end+Vector((0.,.024,.020)),.060,.034,OXIDE,.009))
        upper.append(barrel(k,"Upper knuckle",xx-.042,xx+.042,centre,.028,.042,BRIGHT))
        lower.append(k.beam("Lower stringer",(xx,-4.24,-2.11),(xx,-3.179,-1.307),.065,.086,BRIGHT,.012))
        # The lower flight carries the outer race. Its ears clear the full
        # diameter of the plain bearing while travelling across the drawer.
        lower.append(k.beam("Moving trunnion",(xx,-3.23,-1.345),(xx+.087,-3.174,-1.285),.044,.037,OXIDE,.009))
        lower.append(barrel(k,"Sliding knuckle",xx+.052,xx+.120,centre,.046,.061,OXIDE,slot=True))
    for x in (.279,1.478):
        lower.append(k.tube("End stop",(x-.006,*centre[1:]),(x+.006,*centre[1:]),.021,BRIGHT,sides=20))

def posts(k,flight,x,y,z):
    # A clevis raises the pivot above the serrated bars to let the rail
    # fold inboard without crossing the grating.
    h=Vector((x,y,z-.88+.233))
    d=Vector((0,1,165./236.)).normalized()
    flight.append(k.tube("Boarding stanchion",h+Z*.017,(x,y,z-.018),.021,GRIP,sides=20))
    flight.append(k.tube("Fixed rail socket",(x,y,z-.88),h-Z*.018,.026,BRIGHT,end_radius=.023,sides=18))
    flight.append(k.ring("Post wiper",h-Z*.061,Z,.025,.004,OXIDE,18))
    flight.append(k.tube("Rail pin",h-d*.037,h+d*.037,.021,OXIDE,sides=18))
    flight.append(k.tube("Rail socket",h-d*.016,h+d*.016,.024,BRIGHT,sides=18))
    flight.append(k.beam("Handrail foot bracket",(x,y,z-.88),(.427,y,z-.88),.045,.042,BRIGHT,.006))


def trim(plate,x0,x1,z_cut):
    """Remove the interior of a rectangular cut in an already faired sheet."""
    me=plate.data
    if not me.vertices:return False
    box=plate.bound_box
    if max(p[0] for p in box)<x0 or min(p[0] for p in box)>x1 or min(p[2] for p in box)>z_cut:
        return True
    # Plating is authored in the airframe frame, before rig rebasing.
    assert plate.location.length<1.e-6
    bm=bmesh.new()
    bm.from_mesh(me)
    normal=None
    if me.has_custom_normals:
        normal=bm.verts.layers.float_vector.new("formed")
        bm.verts.ensure_lookup_table()
        for loop,direction in zip(me.loops,me.corner_normals):
            bm.verts[loop.vertex_index][normal]=direction.vector
    for value,I,n in ((x0,0,X),(x1,0,X),(z_cut,2,Z)):
        if not min(v.co[I] for v in bm.verts)<value<max(v.co[I] for v in bm.verts):continue
        bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),
                               dist=.00001,plane_co=n*value,plane_no=n)
    def inside(f):
        p=f.calc_center_median()
        return x0<p.x<x1 and p.z<z_cut
    waste=[f for f in bm.faces if inside(f)]
    if len(waste)==len(bm.faces):
        bm.free()
        return False
    if waste:
        bmesh.ops.delete(bm,geom=waste,context='FACES')
        bmesh.ops.dissolve_degenerate(bm,dist=.00004,edges=list(bm.edges))
        bm.normal_update()
        new=[tuple(v[normal].normalized()) for v in bm.verts] if normal else []
        if normal:bm.verts.layers.float_vector.remove(normal)
        bm.to_mesh(me);me.update()
        if new:me.normals_split_custom_set_from_vertices(new)
    bm.free()
    return True

class PressureReturns:
    """Fold each cut edge back to the pressure deck, including at part stations."""
    def __init__(self):
        self.verts=[]
        self.quads=[]
        self.keys=set()
    def add(self,a,b,p,q,n):
        # Each panel overlaps the neighbouring pressings on the inside.
        key=tuple(sorted(tuple(round(v,5) for v in p0) for p0 in (a,b)))
        if key in self.keys:return
        self.keys.add(key)
        w=(b-a).cross(p-a)
        if w.length<1.e-7:return
        ring=[a,b,q,p]
        if w.dot(n)<0:ring.reverse()
        start=len(self.verts)
        self.verts.extend(ring+[v-.008*n for v in ring])
        for f in ((0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)):
            self.quads.append(tuple(start+i for i in f))
    def trace(self,me):
        for edge in me.edges:
            a,b=[me.vertices[i].co.copy() for i in edge.vertices]
            for x0,x1,z in ((-.915,2.115,-.376),(-5.979,-3.521,-.900)):
                if max(a.z,b.z)>z+.00004 or min(a.x,b.x)<x0-.00004 or max(a.x,b.x)>x1+.00004:
                    continue
                if min(a.z,b.z)>z-.00004 and abs(a.x-b.x)>.00005:
                    # The front tray already closes the centre. Form the
                    # jamb flare where the mould is wider than that tray.
                    if z>-.5 and max(abs(a.y),abs(b.y))<1.424:continue
                    y=math.copysign(max(0.,min(abs(a.y),abs(b.y),1.421 if z>-.5 else .0)-.002),a.y+b.y)
                    self.add(a,b,Vector((a.x,y,z)),Vector((b.x,y,z)),-Z)
                elif abs(a.y-b.y)>.00005:
                    for end,n in ((x0,X),(x1,-X)):
                        if max(abs(a.x-end),abs(b.x-end))<.00004:
                            self.add(a,b,Vector((end,a.y,z+.004)),Vector((end,b.y,z+.004)),n)
    def make(self,k):
        assert self.quads
        return k.mesh("Formed keel return",self.verts,self.quads,[TRIM],wear=.23,smooth=35)

def fairings(k,shell):
    # The pressure deck is continuous above the drawer. Cut the outer
    # plies and their inboard returns as a pair without moving the shoulder.
    bpy.context.view_layer.update()
    original=list(shell)
    returns=PressureReturns()
    for o in original:
        if not o.name.startswith(("Formed pressure hull skin","Formed inner pressure lining","Keel seam")):
            continue
        if trim(o,-.915,2.115,-.376) and trim(o,-5.979,-3.521,-.900):
            if not o.name.startswith("Formed inner"):
                returns.trace(o.data)
            continue
        shell.remove(o)
        bpy.data.objects.remove(o,do_unlink=True)
    shell.append(returns.make(k))
    def panel(name,ctr,size,finish,fillet=.006):
        shell.append(k.box(name,ctr,size,finish,fillet))
    def rod(name,a,b,r,finish,n=20):
        shell.append(k.tube(name,a,b,r,finish,sides=n))

    # Starboard service drawer above the two front legs. Opposite side is
    # closed with a flush maintenance cover using the same perimeter stops.
    panel("Load floor lower skin",(.6,0,-.3665),(3.065,2.861,.023),OXIDE,.006)
    panel("Cassette fixed port fairing",(.6,1.420,-.661),(2.998,.035,.558),BASE,.012)
    panel("Port seam insert",(.6,1.438,-.868),(2.931,.010,.031),OXIDE,.004)
    for side in (-1,1):
        x=.60+side*1.515
        panel("Drawer cheek plate",(x,0,-.657),(.031,2.858,.563),TRIM)
        panel("Formed side stop",(x,-1.429,-.657),(.051,.030,.561),BRIGHT)
        for z in (-.44,-.87):
            rod("Door lock stud",(x,-1.445,z),(x,-1.452,z),.012,OXIDE,8)
        a=.6+side*1.37
        panel("Pressure deck scuff plate",(a,1.442,-.508),(.114,.013,.116),TRIM)
        rod("Quarter-turn inspection cap",(a,1.449,-.508),(a,1.460,-.508),.039,BRIGHT)
    for x in (-.72,.128,1.1,1.95):
        panel("Drawer guide",(x,0,-.949),(.061,2.756,.047),BRIGHT)
    panel("Boarding cassette tray",(.6,0,-.9735),(3.07,2.802,.027),TRIM,.015)
    for x in (-.718,1.905):
        rod("Cassette door hinge",(x-.115,-1.413,-.941),(x+.115,-1.413,-.941),.026,BRIGHT)

    def end_fairing(centre,end):
        # Narrow crown between the two lift ducts. The outboard shoulders
        # stay inside the circular clearance at the forward duct exits.
        x=centre+end*1.243
        ribs=[]
        shape=((-0.014,-1.574),(.010,-1.598),(.024,-1.594),(.069,-1.575),(.109,-1.526),
               (.151,-1.430),(.174,-1.319),(.183,-1.242),(.179,-1.164),(.143,-1.084),
               (.071,-1.016),(.046,-.997),(.015,-.988),(-.015,-1.030))
        stations=((.0,1.),(.177,1.),(.219,.987),(.246,.955),(.260,.798),
                  (.278,.757),(.32,.726),(.411,.619),(.542,.348),(.654,.197),
                  (.77,.176),(.842,.161),(.891,.124),(.898,.071))
        for sign in (-1,1):
            ribs=[]
            for y,f in stations:
                ribs.append([(x+end*(d if d<0. else d*f),sign*y,z) for d,z in shape])
            shell.append(k.loft("Undercarriage nose shoe",ribs,[BASE,TRIM,OXIDE,BRIGHT,SIGNAL],
                      lambda i,j:2 if j in (0,12,13) or i==3 else 3 if j==1 or i==4 else
                      1 if j in (2,3,4) or i==12 else 0,smooth=43))
            # The louvred cheeks protect the returns. The lower fastener
            # line picks up the ends of the two shutter guides.
            for y,f in stations[9:-1]:
                for z,d in ((-1.234,.190),(-1.457,.146)):
                    rod("Formed return anchor",(x+end*.006,sign*y,z),(x+end*d*f,sign*y,z),.014,BRIGHT,8)
            for y in (.316,.378,.437,.495):
                f=next(v+(w-v)*(y-ya)/(yb-ya) for (ya,v),(yb,w) in zip(stations,stations[1:]) if ya<=y<=yb)
                a=(x+end*.180*f,sign*y,-1.194)
                b=(x+end*.172*f,sign*y,-1.327)
                c=(x+end*.152*f,sign*y,-1.424)
                shell.append(k.beam("Cheek slot",a,b,.021,.018,TRIM,.006))
                shell.append(k.beam("Cheek slot",b,c,.021,.018,TRIM,.006))
            y=sign*1.29
            panel("Trunnion rubber strip",(x+end*.003,y,-1.117),(.020,.499,.022),OXIDE,.006)
            for off in (-.206,.206):
                rod("Trunnion latch anchor",(x,y+off,-1.071),(x+end*.014,y+off,-1.071),.017,BRIGHT,8)
            # Inspection strip on the return frame, clear of the neighbouring
            # aft outlet which is only 43 mm behind that plate.
            a=centre-end*1.243
            y=sign*1.196
            panel("Return frame check strip",(a-end*.006,y,-1.328),(.019,.723,.077),TRIM)
            for off in (-.29,.29):
                rod("Thrust stop check",(a,y+off,-1.328),(a-end*.024,y+off,-1.328),.020,BRIGHT,8)
        panel("Recessed tow eye boot",(x+end*.182,0,-1.256),(.022,.306,.143),OXIDE,.011)
        panel("Tow eye door",(x+end*.192,0,-1.256),(.014,.277,.117),TRIM,.006)
        rod("Return catch",(x+end*.194,-.066,-1.242),(x+end*.194,.066,-1.242),.016,BRIGHT)
        panel("Return witness",(x+end*.201,.099,-1.257),(.006,.024,.087),SIGNAL,.002)
        for s in (-1,1):
            rod("Tow shoe blind keeper",(x+end*.147,.131*s,-1.398),(x+end*.173,.131*s,-1.398),.017,BRIGHT,8)

    for aft,centre in ((True,-4.75),(False,.91)):
        anchor=-5.35 if aft else 1.75
        end=-1 if aft else 1
        end_fairing(centre,end)
        panel("Retract unit pressure tray",(centre,0,-.949 if aft else -.976),(2.458,3.239,.058 if aft else .022),OXIDE,.019)
        # The bottom of the central pressure spine takes the stacked shutters.
        panel("Longitudinal keel rail",(centre,0,-1.209),(2.463,.572,.52),TRIM,.053)
        panel("Keel slide strip",(centre,0,-1.468),(2.403,.508,.022),OXIDE,.007)
        for side in (-1,1):
            Y=side
            # An outboard chine rolls into the upper body. Formed return
            # caps conceal the guide tracks when viewed from the apron.
            rings=[]
            for dx,w,drop in ((-1.354,.02,.43),(-1.308,.46,.29),(-1.256,.84,.138),(-1.21,.97,.04),
                    (-1.175,1.,.005),(-1.12,1.,0.),(-.59,1.,0.),(.41,1.,0.),(1.11,1.,0.),
                    (1.168,.98,.008),(1.215,.91,.046),(1.264,.62,.158),(1.295,.23,.282),(1.312,.035,.341)):
                x=centre+dx
                high=-.52 if aft else -.988
                shape=[(1.605,-.945 if aft else -1.010),(1.605,-1.538+drop),(1.621,-1.59+drop),(1.649,-1.60+drop),
                       (1.649+.08*w,-1.57+drop),(1.642+.125*w,-1.486+drop),(1.627+.145*w,-1.27+drop*.62),
                       (1.624+.132*w,-1.078+drop*.23),(1.619+.09*w,-.991),
                       (1.543,-.918 if aft else -.985),(1.208 if aft else 1.435,high-.028 if aft else high-.003),(.904 if aft else 1.292,high),(.898 if aft else 1.292,-.893 if aft else -1.018),(1.345,-.931 if aft else -1.012)]
                rings.append([(x,Y*y,z) for y,z in shape])
            shell.append(k.loft("Service chine",rings,[BASE,TRIM,OXIDE,BRIGHT,SIGNAL],
                lambda i,j:2 if j in (0,1,11,12,13) else 3 if j in (2,3) else
                1 if j in (4,5) else 4 if i==6 and j==6 else 0,smooth=48))
            panel("Sill glide",(centre,Y*1.620,-1.516),(2.387,.022,.075),OXIDE,.009)
            rod("Inboard shutter guide",(centre-1.188,Y*.287,-1.453),(centre+1.188,Y*.287,-1.453),.024,BRIGHT)
            # Transverse slide with a socket centred over the actual pin.
            panel("Trunnion mounting plate",(anchor,Y*1.030,-.984),(.432,.843,.028),BRIGHT,.013)
            panel("Journal rail",(anchor,Y*1.027,-.996),(.24,.768,.022),TRIM,.018)
            for dx in (-.197,.197):
                rod("Cross slide",(anchor+dx,Y*.662,-.987),(anchor+dx,Y*1.391,-.987),.025,BRIGHT)
                for y in (.67,1.393):
                    panel("Guide stop",(anchor+dx,Y*y,-1.006),(.069,.051,.091),OXIDE)
            # Deep bulkhead on the inboard end. The outboard end is
            # relieved at the leg rake and carries the shutter guides.
            xx=centre-1.222*end
            panel("Retract end frame",(xx,Y*.795,-1.299),(.042,1.627,.597),BASE,.012)
            xx=centre+1.222*end
            panel("Thrust frame top",(xx,Y*.795,-1.081),(.042,1.627,.159),BASE,.012)
            panel("Thrust frame inner",(xx,Y*.442,-1.366),(.041,.911,.459),TRIM,.010)
            panel("End shutter guide",(xx,Y*.88,-1.575),(.041,.101,.044),BRIGHT)
            for z in (-1.054,-1.411):
                for x in (centre-.71,centre+.61):
                    panel("Field service recess",(x,Y*.287,z),(.25,.026,.081),OXIDE,.009)
                    for off in (-.074,.074):
                        rod("Access lobe",(x+off,Y*.294,z),(x+off,Y*.308,z),.014,BRIGHT,8)
            for x in (centre-.96,centre-.77,centre+.70,centre+.89):
                panel("Chine panel keeper",(x,Y*1.743,-1.42),(.061,.038,.091),OXIDE,.009)
                rod("Chine locking screw",(x,Y*1.753,-1.424),(x,Y*1.769,-1.424),.014,BRIGHT,8)


    # A shallow removable chase joins the two pressure spines between
    # the lift outlets. Return the exposed ends under the curved belly.
    profiles=[(-3.569,-1.078,.090),(-3.47,-1.083,.128),(-3.20,-1.088,.128),
        (-2.75,-1.099,.124),(-2.35,-1.110,.121),(-1.94,-1.126,.121),
        (-1.30,-1.15,.127),(-1.01,-1.137,.131),(-.84,-1.132,.120)]
    rings=[]
    for x,z,y in profiles:
        rings.append([(x,a*y,z+h) for a,h in ((-1.,.034),(1.,.034),(1.,-.014),(.827,-.038),
                    (.655,-.044),(-.655,-.044),(-.827,-.038),(-1.,-.014))])
    shell.append(k.loft("Ventral transfer chase",rings,[TRIM,BASE,BRIGHT],
            lambda i,j:2 if j in (2,6) else 1 if j==4 else 0,smooth=36))
    for x,z,y in profiles[1:-1]:
        for side in (-1,1):
            rod("Keel cover bolt",(x,side*.060,z-.043),(x,side*.060,z-.049),.010,OXIDE,8)

    # Taper the ends of the boarding drawer into the waist without
    # protruding across the bottom of either lift duct.
    for side in (-1,1):
        rails=[]
        for x,rise,inset in ((2.122,0.,0.),(2.19,.021,0.),(2.31,.145,.016),
                             (2.436,.306,.030),(2.49,.408,.058)):
            rails.append([(x,side*(y-inset),z) for y,z in (
                (1.21,-.355),(1.418,-.398),(1.455,-.455),(1.448,-.870+rise),
                (1.42,-.930+rise),(1.362,-.965+rise),(1.207,-.963+rise))])
        shell.append(k.loft("Lead-in return",rails,[BASE,TRIM],lambda i,j:1 if j in (3,4,5) else 0,smooth=48))
        for n in range(3):
            # A louvred return carries dirt away from the outboard rail.
            a=(2.180+.052*n,side*(1.451-.007*n),-.503)
            b=(a[0]-.020,a[1],-.765+.039*n)
            shell.append(k.beam("Slide outlet",a,b,.021,.017,TRIM,.004))
