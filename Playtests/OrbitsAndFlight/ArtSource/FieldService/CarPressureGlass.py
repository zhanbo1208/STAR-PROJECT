"""Window laminates, pressure seals and floor datums of the Meridian observation car."""
import math
import bpy, bmesh
from mathutils import Vector

def form_lights(kit, source):
    # Preserve the surveyed four frame corners. The windscreen is flat but
    # each return twists between the coach wall and the canted windscreen.
    panels=[o for o in source.objects if o.name.split('.')[0] in ('Panoramic windscreen','Corner return')]
    assert len(panels)==6
    for o in panels:
        name=o.name.split('.')[0]
        face=o.data.polygons[0]
        assert len(face.vertices)==4 and len(o.data.polygons)==1 and o.material_slots[0].name=='TransitGlazing'
        a,b,c,d=[o.matrix_world@o.data.vertices[j].co for j in face.vertices]
        assert max(a.z,b.z)<1.5 and min(c.z,d.z)>3.6
        bpy.data.objects.remove(o,do_unlink=True)
        is_flat=name.startswith('Panoramic')
        outside=Vector((math.copysign(1,a.x),0.,0.)) if is_flat else Vector((0.,math.copysign(1,a.y),0.))
        cols,rows=(4,4) if is_flat else (9,10)
        vertices=[]
        faces=[]
        def at(u,v):
            return a.lerp(b,u).lerp(d.lerp(c,u),v)
        def outward(u,v):
            n=(b-a).lerp(c-d,v).cross((d-a).lerp(c-b,u)).normalized()
            return -n if n.dot(outside)<0. else n
        def idx(i,j):
            return j*(cols+1)+i
        step=(rows+1)*(cols+1)
        for depth in (.006,-.015):
            for j in range(rows+1):
                for i in range(cols+1):
                    u=i/cols
                    v=j/rows
                    vertices.append(at(u,v)+depth*outward(u,v))
        for i in range(cols):
            for j in range(rows):
                f=[idx(i,j),idx(i+1,j),idx(i+1,j+1),idx(i,j+1)]
                faces.extend([f,[k+step for k in reversed(f)]])
        for j in (0,rows):
            for i in range(cols):
                p,q=idx(i,j),idx(i+1,j)
                faces.append([p,q,q+step,p+step])
        for i in (0,cols):
            for j in range(rows):
                p,q=idx(i,j),idx(i,j+1)
                faces.append([p,q,q+step,p+step])
        glass=kit.mesh(name+' laminate',vertices,faces,['TransitGlazing'],wear=.018,smooth=30)
        bm=bmesh.new()
        bm.from_mesh(glass.data)
        bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        bm.normal_update()
        assert all(e.is_manifold for e in bm.edges)
        assert all(f.normal.dot(outside)>.72 for f in bm.faces if all(v.index<step for v in f.verts))
        assert bm.calc_volume(signed=True)>0
        for e in bm.edges:e.smooth=e.calc_face_angle()<.52
        bm.to_mesh(glass.data)
        bm.free()
        # The inside seal also fills the ten millimetre gap between the
        # return and the ceiling at the post. The screen centre rail is metal.
        def edge(p,q,r):
            kit.tube('Compressed glass seal',p,q,r,'WindowGasket',sides=12)
        edge(at(.0,.997),at(1.,.997),.049 if is_flat else .066)
        if is_flat:
            for u in (.0,1.):edge(at(u,.21),at(u,1.),.059)
            edge(at(.5,.236),at(.5,1.),.034)
            for u in (.05,.95):
                p=at(u,.271)
                kit.box('Heater connection',p-outward(u,.271)*.036,(.060,.078,.119),'TractionIron',.017)
                kit.tube('Heater capillary',p,p-outward(u,.271)*.16,.009,'DoorBrass',sides=10)
        else:
            edge(at(.0,.21),at(0.,1.),.046)
            # Two narrow channels follow the chord of the bowed return.
            for v in (.37,.388):
                nodes=[at(i/cols,v)-.020*outward(i/cols,v) for i in range(cols+1)]
                for p,q in zip(nodes,nodes[1:]):
                    kit.tube('Peripheral demister',p,q,.0021,'DoorBrass',sides=6)

def deck(kit, source):
    remove={'Passenger deck','Interior floor finish','Serrated platform threshold','Sill groove','Step edge'}
    # The cabin tilts into the bend but the wheelsets stay on the guideway.
    # Carry the central tub between the two steering units. Open both wells
    # to the deck skin at the actual four axle stations (±5.29 and ±7.11 m).
    remove.update({'Continuous pressed underframe','Bogie cradle','Powered axle','Flanged wheel',
                   'Wheel tyre','Bearing cap','Trailing arm','Bogie sideframe','Spring winding'})
    for o in list(source.objects):
        if o.name.split('.')[0] in remove:bpy.data.objects.remove(o,do_unlink=True)
    iron,red,cream,steel='TractionIron','TransitTeal','EnamelCream','AxlePolish'
    def tub(sections):
        rings=[]
        for x,w,lo,top,r in sections:
            rings.append([(x,-w+r,lo),(x,w-r,lo),(x,w,lo+r),(x,w,top-r),(x,w-r,top),
                          (x,-w+r,top),(x,-w,top-r),(x,-w,lo+r)])
        kit.loft('Pressed bolster well',rings,[iron,red,cream],
                 lambda i,j:2 if j in (3,5) else 1 if j in (2,6) else 0)
    tub([(-4.53,1.8,.75,1.229,.099),(-4.385,1.8,.544,1.25,.127),
         (4.385,1.8,.544,1.25,.127),(4.53,1.8,.75,1.229,.099)])
    for s in (-1.,1.):
        end=[(7.939,1.8,.708,1.235,.129),(8.287,1.797,.529,1.239,.123),
             (8.50,1.79,.52,1.245,.133),(9.6,1.49,.51,1.231,.184),(10.5,.90,.68,1.154,.12)]
        tub(end if s>0 else [(-x,*rest) for x,*rest in end[::-1]])
        for side in (-1.,1.):
            # Turned-out lower edge on the removable skirt. The lateral
            # return is outside the swept circle of the rotating covers.
            x=s*6.232
            kit.box('Bogie skirt return',(x,side*1.754,.994),(3.444,.091,.511),red,.033)
            kit.box('Skirt upper rail',(x,side*1.652,1.226),(3.456,.296,.058),cream,.016)
            kit.box('Reveal',(x,side*1.751,.745),(3.46,.091,.054),iron,.012)
            kit.box('Stainless piping',(x,side*1.797,.762),(3.379,.016,.021),steel,.005)
            kit.box('Brake access skirt',(x,side*1.736,.632),(.744,.102,.242),red,.037)
            for k in range(4):
                kit.box('Air slot',(x+(k-1.5)*.125,side*1.787,.633),(.064,.011,.112),iron,.005)
            for u in (-1.,1.):
                x0=x+u*1.54
                kit.box('Ribbed end',(x0,side*1.739,.66),(.278,.107,.228),red,.029)
                kit.box('Shear plate',(x0,side*1.624,1.032),(.089,.19,.36),iron,.011)
    # RideExpress uses Z=1.29 for the passenger soles and a 56 cm bridge
    # to the top tread at 1.485. Keep the full width of the centre opening.
    kit.box('Passenger deck',(0,0,1.220),(17.,3.105,.102),'CabinLinoleum',.011)
    for sign in (-1,1):
        for j in range(5):
            x=sign*(.85+1.7*j)
            kit.box('Quiet aisle runner',(x,0,1.280),(1.699,1.435,.020),'CabinLinoleum',.002,.61)
            for side in (-1,1):
                kit.box('Saloon rubber tile',(x,side*1.137,1.280),(1.699,.829,.020),'CabinLinoleum',.0025,.095)
                kit.box('Recessed floor spline',(x,side*.720,1.288),(1.698,.014,.004),'AxlePolish',.0008)
                kit.box('Aisle binding',(x,side*.699,1.287),(1.698,.018,.006),'WindowGasket',.001)
        for x in (sign*2.404,sign*5.806):
            for side in (-1,1):
                kit.box('Floor inspection rebate',(x,side*.496,1.290),(.273,.232,.003),'WindowGasket',.0009)
                kit.box('Resilient access plate',(x,side*.496,1.292),(.264,.223,.003),'CabinLinoleum',.0009)
                kit.box('Plate pull',(x,side*.566,1.294),(.077,.013,.003),'AxlePolish',.0008)
        kit.box('Saloon return toe',(sign*8.164,0.,1.375),(.112,2.69,.215),'WindowGasket',.012)
        kit.box('Saloon return plinth',(sign*8.079,0.,1.378),(.088,2.63,.135),'EnamelCream',.022)
        for u in (-1,1):
            # Side skirting includes a continuous, recessed warm air slot.
            length=8.15 if sign==1 else 7.171
            x=u*(8.156-length*.5)
            kit.box('Saloon air duct',(x,sign*1.515,1.394),(length,.15,.247),'WindowGasket',.008)
            kit.box('Crash rail',(x,sign*1.456,1.467),(length,.065,.126),'EnamelCream',.017)
            kit.box('Air slot rebate',(x,sign*1.421,1.332),(length,.058,.055),'TractionIron',.006)
            kit.box('Slot air vane',(x,sign*1.417,1.384),(length,.041,.01),'AxlePolish',.004)
        for x in (-7.49,-2.5,2.5,7.49):
            kit.box('Pier boot',(x,sign*1.43,1.407),(.255,.215,.219),'WindowGasket',.014)
            kit.box('Pier clamp',(x,sign*1.43,1.544),(.251,.212,.03),'AxlePolish',.007)
    kit.box('Recessed vestibule mat',(0.,-1.150,1.290),(1.82,.796,.006),'WindowGasket',.002,.6)
    for j in range(22):
        kit.box('Ribbed scraper',(0.,-.79-.034*j,1.296),(1.824,.022,.011),'CabinLinoleum',.004,.72)
    for side in (-1,1):
        kit.box('Threshold retainer',(.907*side,-1.153,1.296),(.023,.796,.014),'AxlePolish',.004)
        kit.box('Recessed floor strip',(.884*side,-1.155,1.298),(.013,.737,.008),'DoorBrass',.002)
        kit.box('Sealed jamb shoe',(side,-1.568,1.421),(.164,.336,.253),'TractionIron',.018)
    kit.box('Inner sill blade',(0.,-1.544,1.288),(1.825,.03,.023),'AxlePolish',.006)

def fit(kit, source):
    form_lights(kit,source)
    deck(kit,source)
