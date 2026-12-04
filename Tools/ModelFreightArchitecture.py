"""Freight kit in metres. The entrance of each building points along negative X."""
import math
import os
from pathlib import Path
import bpy
from mathutils import Vector

OUT = Path(__file__).resolve().parents[1] / "ArtSource/Freight"
FINISH = ("Shell","Clay","Bone","Frame","Tread","Grille","Glass","Stripe",
          "Refinery","Security","MineID","Lamp","Deck","Handling","Pipe","Liner")


class Kit:
    def __init__(self):
        self.vertices, self.faces, self.uvs = [], [], []

    def face(self, ids, finish, smooth=False):
        points = [Vector(self.vertices[i]) for i in ids]
        normal = (points[1]-points[0]).cross(points[2]-points[0]).normalized()
        right = Vector((-normal.y, normal.x, 0)).normalized() if abs(normal.z)<.995 else Vector((1,0,0))
        up = normal.cross(right).normalized()
        uv = [(p.dot(right),p.dot(up)) for p in points]
        self.faces.append((ids,smooth))
        self.uvs.append(self.tile(uv,finish))

    @staticmethod
    def tile(uv, finish):
        # Cell padding plus a two-texel inset isolates the trim through mip levels.
        idx = FINISH.index(finish)
        us, vs = zip(*uv)
        def relative(v, values):
            return (v-min(values))/max(.00001,max(values)-min(values))
        return [((idx%4+.02+.96*relative(u,us))/4,
                 (3-idx//4+.02+.96*relative(v,vs))/4) for u,v in uv]

    def rings(self, rings, finish, smooth=False, caps=True):
        first=len(self.vertices)
        rings=[list(r) for r in rings]
        for ring in rings:
            self.vertices.extend([tuple(p) for p in ring])
        n=len(rings[0])
        if caps:
            self.face(list(reversed(range(first,first+n))),finish)
        for j in range(len(rings)-1):
            lo=first+j*n
            for i in range(n):
                k=(i+1)%n
                self.face([lo+i,lo+k,lo+n+k,lo+n+i],finish,smooth)
        if caps:
            last=first+(len(rings)-1)*n
            self.face(list(range(last,last+n)),finish)

    def box(self, center, size, finish, bevel=.035, axes=None):
        a,b,h=(v*.5 for v in size)
        c=min(bevel,a*.35,b*.35,h*.45)
        # Clipped corners, chamfered shoulders and vertical wall faces.
        def ring(z, inset):
            w,d=a-inset,b-inset
            clip=max(c*.33,c-inset*.65)
            coords=[(-w+clip,-d),(w-clip,-d),(w,-d+clip),(w,d-clip),
                    (w-clip,d),(-w+clip,d),(-w,d-clip),(-w,-d+clip)]
            return [Vector(center)+(axes@Vector((x,y,z)) if axes else Vector((x,y,z))) for x,y in coords]
        self.rings([ring(-h,c),ring(-h+c,0),ring(h-c,0),ring(h,c)],finish)

    def beam(self, a, b, width, depth, finish, bevel=.035):
        a,b=Vector(a),Vector(b)
        orient=(b-a).to_track_quat('Z','Y').to_matrix()
        self.box((a+b)/2,(width,depth,(b-a).length),finish,bevel,orient)

    def cylinder(self, x,y, profile, finish, sides=20):
        rings=[[(x+r*math.cos(i*math.tau/sides),y+r*math.sin(i*math.tau/sides),z)
                for i in range(sides)] for z,r in profile]
        self.rings(rings,finish,True)

    def hull(self, x0, x1, width, low, high, shoulder, finish, cy=0):
        w=width*.5
        section=[(-w+.28,low),(w-.28,low),(w,low+.28),(w,high-shoulder),
                 (w-shoulder,high),(-w+shoulder,high),(-w,high-shoulder),(-w,low+.28)]
        self.rings([[(x,cy+y,z) for y,z in section] for x in (x0,x1)],finish)

    def side_plate(self, y, thickness, outline, finish):
        # CCW in X/Z has normal -Y; build the solid toward negative Y.
        self.rings([[(x,side,z) for x,z in outline] for side in (y+thickness/2,y-thickness/2)],finish)

    def plaque(self,x,y,z,w,h,finish):
        # Negative X face. Horizontal is -Y when viewed from outside in Blender.
        start=len(self.vertices)
        self.vertices.extend([(x,y+w/2,z-h/2),(x,y-w/2,z-h/2),
                              (x,y-w/2,z+h/2),(x,y+w/2,z+h/2)])
        self.face(list(range(start,start+4)),finish)

    def export(self, label):
        mesh=bpy.data.meshes.new(label)
        mesh.from_pydata(self.vertices,[],[f for f,_ in self.faces])
        mesh.update()
        uv=mesh.uv_layers.new(name="FreightFinish")
        detail=mesh.uv_layers.new(name="SurfaceMetres")
        for poly,(_,smooth),coords in zip(mesh.polygons,self.faces,self.uvs):
            poly.use_smooth=smooth
            normal=poly.normal
            across=Vector((-normal.y,normal.x,0)).normalized() if abs(normal.z)<.995 else Vector((1,0,0))
            along=normal.cross(across)
            for loop,pair in zip(poly.loop_indices,coords):
                uv.data[loop].uv=pair
                p=mesh.vertices[mesh.loops[loop].vertex_index].co
                detail.data[loop].uv=(p.dot(across)/2.8,p.dot(along)/2.8)
        obj=bpy.data.objects.new(label,mesh)
        bpy.context.collection.objects.link(obj)
        mesh.materials.append(bpy.data.materials.new("FreightFinish"))
        bpy.context.view_layer.objects.active=obj
        obj.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(OUT/(label+".fbx")),use_selection=True,
                                 bake_anim=False,axis_forward="-Y",axis_up="Z",mesh_smooth_type="FACE")
        print("FREIGHT_ARCHITECTURE",label,len(mesh.polygons),"faces")


def cabin(k):
    # Independent jack shoes leave daylight below the pressure vessel.
    for x in (-4.4,.15,4.4):
        for y in (-2.35,2.35):
            k.box((x,y,.18),(1.23,1.07,.36),"Frame",.13)
            k.cylinder(x,y,[(.33,.32),(.65,.32),(.7,.21),(1.34,.21)],"Pipe",12)
            k.box((x,y,1.19),(.87,.8,.57),"Frame",.09)
            k.beam((x-.57,y,1.65),(x-.18,y,.87),.19,.24,"Frame")
    k.hull(-5.45,5.52,5.92,1.42,5.15,.66,"Liner")
    # Discrete pressure bays, sprung orange shoulders and a deep seal at every frame.
    for x in (-4.27,-2.13,.01,2.15,4.29):
        k.hull(x-.99,x+.99,6.08,1.65,5.22,.72,"Shell")
        k.hull(x-.99,x+.99,6.17,4.22,5.32,.73,"Clay")
        k.hull(x-1.115,x-1.00,6.29,1.52,5.41,.78,"Frame")
        for y in (-3.06,3.06):
            s=1 if y>0 else -1
            k.box((x,y,3.03),(1.75,.08,1.86),"Frame",.03)
            k.box((x,y+.056*s,3.09),(1.50,.10,1.53),"Handling" if x>2 else "Shell",.09)
            k.box((x,y+.12*s,3.50),(1.17,.045,.46),"Grille" if x<0 else "Glass",.035)
            k.box((x-.53,y+.11*s,2.55),(.30,.055,.12),"Stripe",.015)
        k.box((x,.2,5.34),(1.67,2.40,.12),"Grille")
        # Removable shoulder cassettes, with separate straps, lock dogs and a
        # recessed duct. Their fastening points follow the bay's real dimensions.
        for sign in (-1,1):
            y=sign*3.16
            k.beam((x-.68,y,2.27),(x-.68,y,3.82),.11,.10,"Frame",.016)
            k.beam((x+.68,y,2.27),(x+.68,y,3.82),.11,.10,"Frame",.016)
            for dx in (-.68,.68):
                k.box((x+dx,y+sign*.062,2.65),(.15,.09,.21),"Pipe",.018)
            k.box((x,y+sign*.045,4.06),(1.34,.12,.12),"Liner",.014)
            k.beam((x-.77,sign*2.99,4.58),(x-.77,sign*2.41,5.17),.13,.09,"Frame",.018)
        if x>0:
            k.box((x,-1.52,6.45),(1.38,.88,.095),"Grille",.024)
    for y in (-2.73,2.73):
        k.beam((-5.2,y,1.56),(5.22,y,1.56),.24,.24,"Pipe")
    # Two roof-mounted service drums have their own reinforced end caps.
    for x in (1.3,3.52):
        k.hull(x-.98,x+.98,2.29,5.04,6.43,.42,"Clay",cy=-1.53)
        for dx in (-.78,.79):
            k.hull(x+dx-.07,x+dx+.07,2.40,5.03,6.51,.43,"Frame",cy=-1.53)
    # Walkable boarding ramp, inset door and threshold lamps.
    k.hull(-5.71,-5.38,3.73,1.63,4.92,.45,"Frame")
    k.plaque(-5.722,0,3.26,2.67,2.85,"Bone")
    k.plaque(-5.734,0,3.13,1.99,2.5,"Handling")
    k.plaque(-5.742,0,3.68,1.52,.41,"Glass")
    # Split pressure door, sill, two jambs and the projecting inspection hood.
    k.box((-5.765,0,3.07),(.045,.064,2.14),"Frame",.009)
    for sign in (-1,1):
        k.box((-5.80,sign*1.14,3.10),(.15,.16,2.70),"Bone",.025)
        k.box((-5.89,sign*1.14,2.86),(.06,.11,.35),"Frame",.01)
        k.beam((-5.92,sign*1.15,4.35),(-6.17,sign*.98,4.56),.16,.18,"Frame")
    k.box((-5.99,0,4.61),(.52,2.84,.24),"Frame",.055)
    k.plaque(-6.255,0,4.60,1.76,.19,"MineID")
    k.box((-6.14,0,4.47),(.15,.81,.065),"Lamp",.012)
    k.box((-6.08,0,1.60),(1.56,3.25,.29),"Tread")
    k.box((-5.84,0,4.91),(1.18,3.94,.22),"Clay",.08)
    for y in (-1.53,1.53):
        k.beam((-12.,y,.14),(-6.65,y,1.67),.20,.28,"Frame")
        k.beam((-10.85,y,.91),(-6.75,y,2.42),.09,.10,"Pipe")
        for x in (-10.85,-8.8,-6.8):
            z=.19+(x+12)*.274
            k.beam((x,y,z),(x,y,z+.74),.07,.07,"Pipe",.015)
        s=1 if y>0 else -1
        k.side_plate(y+s*.05,.24,[(-11.98,.08),(-6.62,1.52),(-6.42,2.55),
                                    (-7.10,2.60),(-9.5,1.43),(-11.98,.40)],"Frame")
        k.beam((-7.56,y+s*.13,2.26),(-6.67,y+s*.13,2.52),.12,.11,"Clay")
        k.box((-6.68,y,2.38),(.27,.18,.19),"Lamp")
    for i in range(19):
        x=-11.91+i*.286
        k.box((x,0,.07+i*.079),(.315,2.87,.16),"Tread",.018)
    # The clipped service blade is deliberately asymmetric, with louvred intercom boxes.
    y=3.52
    k.box((-4.3,y,1.1),(.82,.86,2.20),"Frame")
    k.beam((-4.3,y,1.7),(-4.3,y,6.74),.41,.46,"Clay")
    k.beam((-4.3,y,6.48),(-3.52,y,8.76),.48,.44,"Clay")
    k.beam((-3.52,y,8.76),(-2.66,y,9.57),.26,.42,"Clay")
    k.side_plate(y,.55,[(-4.61,5.71),(-3.97,5.81),(-3.27,7.76),(-2.66,9.55),
                        (-3.76,8.70),(-4.61,7.58)],"Clay")
    for i in range(3):
        x=-4.26+i*.21
        k.box((x,y,6.40+i*.77),(.82,.68,.60),"Frame",.06)
        k.plaque(x-.414,y,6.41+i*.77,.55,.22,"Grille")
        k.box((x,y+.354,6.46+i*.77),(.57,.064,.24),"Liner",.022)
        for channel in range(2):
            k.box((x-.11+channel*.20,y+.398,6.44+i*.77),(.13,.035,.062),"Lamp",.006)
    k.beam((-4.43,y+.23,1.65),(-4.43,y+.23,5.85),.09,.09,"Pipe",.015)
    k.plaque(-5.724,2.32,3.20,1.01,.54,"MineID")
    # The exposed end frame carries two diagonal crash struts and a recessed sill.
    for side in (-1,1):
        k.beam((-5.89,side*1.54,1.68),(-5.85,side*2.42,2.58),.25,.22,"Shell")
        k.beam((-5.83,side*2.43,2.59),(-5.82,side*2.43,4.02),.28,.19,"Frame")
        k.box((-5.95,side*2.41,3.39),(.08,.22,.70),"Tread")
        k.box((-5.98,side*2.41,3.66),(.07,.24,.09),"Lamp",.01)
    # Skirt armour hangs from the pressure bays. Offset cut-outs reveal the
    # transverse beams, feet and the long return line below the cabin.
    for side in (-1,1):
        for i,x in enumerate((-4.20,-1.72,.76,3.24)):
            z=2.43 if i in (1,2) else 2.14
            outline=[(x-.83,1.51),(x+.24,1.42),(x+1.02,1.95),
                     (x+1.02,z+.28),(x-.66,z+.28),(x-.93,z-.08)]
            k.side_plate(side*3.21,.18,outline,"Shell")
            k.box((x+.12,side*3.32,z+.13),(1.21,.055,.105),"Clay",.016)
        for x in (-4.19,.68,3.17):
            k.beam((x,side*2.66,1.83),(x+.53,side*2.66,.75),.24,.23,"Frame")
    # Rear exchanger: an asymmetric package with actual fins and two feed elbows.
    k.hull(4.67,6.24,2.08,2.09,4.26,.34,"Frame",cy=-2.24)
    for j in range(9):
        k.box((4.82+j*.152,-3.32,3.15),(.071,.27,1.50),"Pipe",.012)
    for z in (2.38,3.94):
        k.beam((5.26,-2.98,z),(6.41,-2.98,z),.18,.18,"Pipe")
        k.beam((6.41,-2.98,z),(6.41,-1.48,z),.18,.18,"Pipe")
    k.hull(4.49,6.06,2.38,4.40,5.36,.35,"Clay",cy=1.20)
    for x in (4.68,5.87):
        k.hull(x-.065,x+.065,2.50,4.32,5.42,.37,"Frame",cy=1.20)


def container(k):
    k.box((0,0,1.27),(5.93,2.35,2.44),"Handling",.09)
    for s in (-1,1):
        for i in range(13):
            k.box((-2.76+i*.46,s*1.195,1.28),(.17,.075,2.06),"Handling",.028)
        for z in (.13,2.43):
            k.box((0,s*1.18,z),(6.01,.16,.16),"Frame")
        for y in (-.59,.59):
            k.box((s*3.001,y,1.29),(.085,1.07,2.16),"Shell")
            k.box((s*3.062,y,1.30),(.075,.07,2.06),"Pipe",.018)
        for y in (-1.1,1.1):
            for z in (.17,2.43):
                k.box((s*2.92,y,z),(.23,.23,.30),"Bone")
    k.plaque(-3.056,.62,1.64,.69,.23,"MineID")


def service_pod(k):
    for x in (-2.82,2.82):
        for y in (-1.43,1.43):
            k.box((x,y,.27),(.8,.72,.54),"Frame")
    k.hull(-3.39,3.38,3.51,.43,3.06,.52,"Shell")
    for x in (-2.52,-.84,.84,2.52):
        k.hull(x-.79,x+.79,3.61,2.19,3.19,.48,"Clay")
        k.box((x,-1.78,1.55),(1.42,.10,1.31),"Handling")
        k.box((x,-1.84,1.79),(1.18,.06,.62),"Grille")
        k.box((x,.34,3.24),(1.19,1.73,.15),"Grille")
    for x in (-3.34,-1.68,0,1.68,3.34):
        k.hull(x-.08,x+.08,3.71,.45,3.28,.55,"Frame")
    k.plaque(-3.432,0,1.85,2.84,.83,"MineID")
    for y in (-1.25,1.25):
        k.beam((-3.42,y,.79),(-4.04,y,.79),.28,.28,"Pipe")


def service_road(k):
    for y in (-4.06,4.06):
        k.box((0,y,.035),(11.94,8.08,.07),"Liner",.015)
    for side in (-1,1):
        for edge in (7.52,7.78):
            k.box((0,side*edge,.083),(11.97,.105,.028),"Bone",.005)
    k.box((0,0,.083),(11.97,.126,.028),"Bone",.005)

def ops_pylon(k):
    # Field-readable station ID panel on a narrow folded, free-standing spine.
    k.box((.08,0,.14),(1.18,1.86,.28),"Tread",.09)
    k.box((.10,.64,1.42),(.44,.34,2.57),"Frame",.07)
    k.box((.08,-.64,1.02),(.38,.28,1.95),"Frame",.06)
    k.hull(-.22,.27,2.76,1.36,2.94,.19,"Clay")
    k.box((-.255,0,2.18),(.11,2.56,1.28),"Frame",.045)
    k.plaque(-.32,0,2.19,2.37,1.09,"Liner")
    k.box((-.31,0,2.91),(.36,2.72,.12),"Frame",.025)
    k.plaque(-.494,-.85,2.91,.40,.06,"Lamp")
    k.side_plate(.73,.28,[(0,2.8),(.37,2.78),(.44,3.76),(.08,4.10),(-.16,3.53)],"Clay")
    k.box((-.01,.73,3.41),(.44,.39,.31),"Frame",.052)
    k.plaque(-.239,.73,3.41,.20,.09,"Lamp")
    k.plaque(-.146,.63,.99,.28,.41,"MineID")


def manifold(k):
    k.cylinder(0,0,[(.25,.89),(.55,1.05),(1.25,.90),(1.56,.64)],"Shell",12)
    k.cylinder(0,0,[(1.54,.68),(1.70,.61)],"Clay",12)
    for i in range(4):
        yaw=i*math.pi/2
        dx,dy=math.cos(yaw),math.sin(yaw)
        def p(rad,z):return (rad*dx,rad*dy,z)
        k.beam(p(.69,1.11),p(2.28,.72),.57,.48,"Clay")
        k.beam(p(2.15,.85),p(2.87,.22),.41,.35,"Frame")
        k.box(p(2.79,.14),(.73,.73,.28),"Tread")
        k.beam(p(.84,1.35),p(2.17,.99),.12,.12,"Pipe")


def walk(k):
    k.box((0,0,.07),(3.86,1.78,.14),"Grille",.03)
    for y in (-.87,.87):
        k.box((0,y,.10),(3.96,.10,.13),"Frame",.02)
        for x in (-1.65,1.65):
            k.box((x,y,.174),(.23,.082,.025),"Bone",.006)


def deck(k):
    # Narrow joints, inset service hatches and the painted touchdown brackets.
    for i in range(6):
        for j in range(4):
            k.box(((i-2.5)*6,(j-1.5)*6.5,.004),(5.985,6.484,.008),"Deck",.002)
    for sx in (-1,1):
        for sy in (-1,1):
            k.box((sx*4.7,sy*3.95,.023),(1.62,.16,.03),"Stripe",.006)
            k.box((sx*5.44,sy*3.29,.023),(.15,1.46,.03),"Stripe",.006)
        for i in range(3):
            k.box((sx*11.4,(i-1)*1.32,.018),(2.12,1.22,.026),"Tread",.006)
    # Chamfered landing target and removable tie-down hatches read from the cockpit.
    for cx,rx,ry in ((0,3.83,3.09),(-11.4,1.63,2.57),(11.4,1.63,2.57)):
        c=.62
        ring=[(-rx+c,-ry),(rx-c,-ry),(rx,-ry+c),(rx,ry-c),
              (rx-c,ry),(-rx+c,ry),(-rx,ry-c),(-rx,-ry+c)]
        for a,b in zip(ring,ring[1:]+ring[:1]):
            k.beam((cx+a[0],a[1],.039),(cx+b[0],b[1],.039),.082,.031,"Handling",.008)
    for side in (-1,1):
        for x in (-10.8,0.,10.8):
            k.box((x,side*12.67,.042),(4.63,.49,.066),"Frame",.03)
            k.box((x,side*12.67,.082),(3.66,.31,.047),"Grille",.01)
            for dx in (-1.86,1.86):
                k.box((x+dx,side*12.67,.111),(.24,.19,.033),"Lamp",.006)
        # Tapered docking flanges form the stepped silhouette of the dark pad.
        for x in (-8.5,5.8):
            end=side*14.33
            k.box((x,side*13.56,-.021),(3.5,1.14,.11),"Frame",.06)
            k.box((x,end,-.040),(2.83,.49,.09),"Deck",.035)
            for dx in (-.9,.9):
                k.box((x+dx,side*13.57,.052),(.19,1.11,.065),"Handling",.015)


def apron_plates(k):
    # Twelve-metre handling apron. Narrow joints, bolted drain and replaceable
    # wheel plates retain their scale across a wide loading court.
    for i in range(3):
        for j in range(2):
            k.box(((i-1)*4,(j-.5)*6,.006),(3.98,5.98,.012),"Liner",.002)
    for x in (-4.,0.,4.):
        k.box((x,5.50,.022),(3.64,.36,.025),"Grille",.005)
    for y in (-2.2,2.2):
        k.box((-4.93,y,.024),(.62,1.16,.029),"Deck",.004)


def shed(k, x0, y, span, depth, eave, ridge, soffit=0.):
    """Folded shed roof, interlocking panel courses and bolted eave flashing."""
    k.hull(x0,x0+depth,span,soffit,ridge,ridge-eave,"Shell",cy=y)
    n=math.ceil(depth/5.8)
    for i in range(n):
        a=x0+i*depth/n+.045
        b=x0+(i+1)*depth/n-.045
        k.hull(a,b,span+.32,eave-.55,ridge+.18,ridge-eave,"Handling",cy=y)
    for s in (-1,1):
        k.box((x0+depth/2,y+s*span/2,eave-.65),(depth+.23,.37,.40),"Bone")
        for i in range(n+1):
            k.box((x0+i*depth/n,y+s*(span/2+.08),eave*.48),(.28,.29,eave*.96),"Frame")


def transfer_hall(k):
    shed(k,-42,0,74,85,15.,24.)
    for y in (-24,0,24):
        k.box((-42.27,y,6.02),(.66,16.,12.),"Frame")
        k.plaque(-42.62,y,5.76,14.2,10.9,"Grille")
        k.box((-43.5,y,12.36),(3.70,18.2,.65),"Shell")
        for s in (-1,1):
            k.box((-42.75,y+s*8.31,2.15),(.83,.78,4.3),"Stripe")
            k.plaque(-43.07,y+s*6.11,11.22,1.65,.30,"Lamp")
    k.plaque(-42.04,0,19.38,8.45,2.53,"MineID")


def refinery(k):
    # Two-storey process hall rises behind the much lower vehicle lintel.
    shed(k,11,0,74,29.,13.4,21.7,8.2)
    shed(k,22.5,-1,55,26.,20.6,33.8,9.2)
    for side in (-1,1):
        k.hull(10.8,40.2,22.5,0.,8.4,.55,"Shell",cy=25.6*side)
        k.hull(26.,48.5,11.8,0.,9.5,.62,"Handling",cy=20.2*side)
        for x in (12.,22.,32.,42.):
            k.box((x,side*13.6,4.21),(1.28,.72,8.42),"Frame")
            k.box((x,side*13.28,6.20),(1.04,.12,.45),"Lamp")
    for x in (15.,29.,39.):
        for y in (-7.1,7.1):
            k.box((x,y,8.05),(2.46,.48,.22),"Lamp")
    for x in (-1.,12.,25.,38.,48.):
        for y in (-13.35,13.35):
            k.box((x,y,.29),(3.40,.43,.58),"Stripe",.06)
    for y in (-24,24):
        k.hull(-16.0,16.,18.,0.,10.4,1.1,"Shell",cy=y)
        for j in range(4):
            k.hull(-15.7+j*7.5,-8.43+j*7.5,18.25,3.2,10.53,1.12,"Frame",cy=y)
        for j in range(3):
            k.plaque(-16.02,y-5.7+j*5.5,6.2,4.95,3.5,"Grille")
        k.plaque(-16.03,y,2.70,4.85,.82,"MineID")
        k.box((-.75,y,10.68),(32.3,18.45,.45),"Handling")
        for yy in (y-8.72,y+8.72):
            k.beam((-15.5,yy,11.77),(14.98,yy,11.77),.10,.10,"Pipe")
            for x in (-15.5,-9.,-2.6,3.8,10.2,15.0):
                k.box((x,yy,11.18),(.10,.10,1.17),"Pipe")
    # The paired lanes remain open under the bridge. Side exits lead around the hall.
    for y in (-14.2,0,14.2):
        k.box((-10,y,3.46),(2.22,1.18,6.92),"Frame",.12)
        k.box((-10,y,.60),(3.52,1.65,1.20),"Stripe",.12)
    k.box((-10.,0,8.10),(6.9,29.7,2.89),"Shell",.16)
    for y, sign in ((7.10,"Refinery"),(-7.10,"Security")):
        k.box((-13.56,y,8.10),(.38,13.76,2.68),"Frame")
        k.plaque(-13.764,y,8.11,12.91,2.52,sign)
        for dy in (-5.9,5.9):
            k.box((-11.7,y+dy,6.60),(1.72,.39,.16),"Lamp")
    # The image places a dark, raised service room over the right-hand wing.
    k.hull(-12.4,7.8,13.2,10.92,13.28,.65,"Frame",cy=-24.6)
    for j in range(4):
        k.box((-9.9+j*4.65,-25.4,13.35),(4.3,4.9,.23),"Shell",.075)
    k.box((-12.56,-24.6,12.11),(.30,10.5,1.50),"Liner",.08)
    k.plaque(-12.73,-24.6,12.19,8.26,.61,"Glass")
    for y in (-30.6,-26.7,-22.8,-18.9):
        k.box((-12.75,y,12.05),(.29,.20,1.70),"Frame",.035)
    for y in (-29.5,-20.7):
        k.box((-12.81,y,12.91),(.16,.38,.14),"Lamp",.018)
    # An open service tower connects the upper roof and the process stacks.
    for a in (13.4,17.5):
        for b in (22.3,24.8):
            k.beam((a,b,16.2),(a,b,33.65),.33,.33,"Frame")
    for z in (19.8,25.4,31.):
        k.box((15.45,23.55,z),(4.75,3.02,.36),"Grille")
        k.beam((13.4,24.8,z+.25),(17.5,24.8,z+4.55),.16,.18,"Frame")
    for y in (4.2,9.8,15.4):
        k.box((22.32,y,31.55),(.34,1.09,.36),"Lamp",.035)
    # Asymmetrical stacks, service platforms and external feed pipes.
    for x,y,h,r in ((14,32.3,40.0,3.10),(24.8,28.8,34.1,4.18)):
        k.cylinder(x,y,[(0,r+1.),(1.4,r+1.),(2.,r),(h-1,r),(h,r*.88)],"Clay",28)
        for f in (.14,.46,.77,.97):
            z=f*h
            k.cylinder(x,y,[(z,r+.19),(z+.29,r+.19)],"Frame",28)
        k.cylinder(x,y,[(h-.08,r*.90),(h+.17,r*.90)],"Liner",28)
        for side in (-.43,.43):
            k.beam((x-r-.32,y+side,1.2),(x-r-.32,y+side,h-.82),.075,.075,"Pipe")
        for step in range(2,int(h*2)-1):
            k.box((x-r-.32,y,step*.5),(.12,.92,.07),"Pipe",.012)
        for z in (h*.46,h-.70):
            # Perforated maintenance balcony. The centre is buried in the flue,
            # individual supports and an outside guard ring carry the balcony.
            k.cylinder(x,y,[(z-.12,r+.62),(z+.025,r+.62)],"Grille",28)
            outer=r+.54
            for n in range(12):
                t=math.tau*n/12;u=t+math.tau/12
                px,py=x+outer*math.cos(t),y+outer*math.sin(t)
                k.beam((px,py,z+.02),(px,py,z+.86),.065,.065,"Frame",.012)
                k.beam((px,py,z+.86),(x+outer*math.cos(u),y+outer*math.sin(u),z+.86),.075,.075,"Pipe",.012)
    for y in (-17.,16.5):
        for x in (-20.,4.8):
            k.box((x,y,3.73),(.19,.19,7.46),"Frame")
            k.beam((x,y,7.35),(x+.83,y,7.79),.18,.20,"Frame")
            k.box((x+.80,y,7.82),(1.35,.39,.20),"Lamp")
    for y in (-11.4,-4.2,4.2,11.4):
        k.box((-3.64,y,.06),(32.3,.18,.12),"Bone",.014)
    # Unequal wings frame the two free lanes. A projecting control block,
    # recessed service shutters and a faded bay number face the approach.
    k.hull(-19.2,-4.7,15.8,3.02,9.42,.62,"Frame",cy=-26.4)
    k.box((-19.29,-26.4,6.16),(.22,14.45,4.76),"Shell",.08)
    for y in (-32.8,-30.2,-23.8,-19.9):
        k.box((-19.45,y,6.26),(.12,.12,4.31),"Frame",.018)
    for a,b in [((-1.28,1.43),(.88,1.43)),((.88,1.43),(1.19,1.12)),
                ((1.19,1.12),(1.19,.36)),((1.19,.36),(-1.12,-.92)),
                ((-1.12,-.92),(-1.12,-1.39)),((-1.12,-1.39),(1.25,-1.39))]:
        u,v=Vector(a),Vector(b)
        direction=(v-u).normalized()
        edge=Vector((-direction.y,direction.x))*.23
        first=len(k.vertices)
        k.vertices.extend([(-19.49,-26.55-p.x,6.30+p.y) for p in (u-edge,v-edge,v+edge,u+edge)])
        k.face(list(range(first,first+4)),"Clay")
    for y in (-31.9,-20.65):
        k.box((-18.7,y,1.67),(1.30,2.31,3.34),"Frame",.13)
        k.plaque(-19.36,y,1.92,1.72,1.55,"Grille")
    for side in (-1,1):
        for dy in (0,.64):
            yy=side*(34.16+dy)
            k.beam((-10,yy,2.74),(18.4,yy,2.74),.30,.30,"Pipe")
            k.beam((18.4,yy,2.74),(18.4,yy,8.38),.30,.30,"Pipe")
        for xx in (-9.,-1.,7.,15.):
            k.box((xx,side*34.46,2.48),(.32,1.32,.35),"Frame")
    # Folded fascia and clerestory separate the two roof silhouettes at distance.
    for y in range(-18,19,4):
        k.box((22.25,y,24.67),(.42,3.74,1.31),"Frame",.035)
        k.plaque(22.02,y,24.73,3.11,.67,"Glass")
    for x,y,z in ((-12.1,35.5,9.3),(-15.8,-34.2,10.1)):
        k.beam((x,y,.25),(x,y,z),.22,.24,"Frame")
        k.beam((x,y,z),(x-1.29,y,z+.62),.24,.25,"Frame")
        k.box((x-1.22,y,z+.58),(1.21,.43,.18),"Lamp")
    # Lower refinery annex on the left and a cantilevered security gallery
    # on the right leave a clear break in the skyline on either side.
    k.hull(-14.4,9.7,17.2,.12,5.87,.61,"Shell",cy=40.5)
    k.box((-1.85,40.5,5.92),(26.10,17.84,.42),"Frame",.10)
    for yy in (35.2,41.1,46.2):
        k.plaque(-14.45,yy,3.12,3.55,2.28,"Grille")
        k.box((-14.77,yy,4.48),(1.22,4.29,.24),"Handling")
    k.hull(-16.8,8.7,15.1,3.08,8.26,.38,"Shell",cy=-40.3)
    k.box((-4.05,-40.3,8.35),(25.88,15.53,.34),"Frame")
    for yy in (-35.2,-40.2,-45.3):
        k.box((-13.8,yy,1.64),(1.72,1.31,3.28),"Frame",.10)
    for yy in (-46.4,-42.1,-37.8):
        k.plaque(-16.84,yy,4.25,3.19,.49,"Grille")
    for xx in (-14.,-5.7,2.6,8.2):
        k.box((xx,-47.35,8.91),(.10,.10,1.06),"Pipe",.02)
    k.beam((-14.,-47.35,9.42),(8.2,-47.35,9.42),.10,.10,"Pipe",.02)


def build_architecture():
    OUT.mkdir(parents=True,exist_ok=True)
    selected=set(filter(None,os.environ.get("MERIDIAN_FREIGHT_MESHES","").split(",")))
    for label,build in (("FieldCabin",cabin),("ISOBox",container),("Manifold",manifold),
                        ("GrateRun",walk),("BerthPanels",deck),("RefineryGate",refinery),
                        ("TransferHall",transfer_hall),("ServicePod",service_pod),("ServiceRoad",service_road),
                        ("ApronPlates",apron_plates),("OpsPylon",ops_pylon)):
        if selected and "SM_"+label not in selected:
            continue
        bpy.ops.wm.read_factory_settings(use_empty=True)
        kit=Kit()
        build(kit)
        kit.export("SM_"+label)


if __name__ == "__main__":
    build_architecture()
