"""Metric field fragments, surfaces in the Meridian dry basin."""
import random
from Workshop import *
rand=random.Random(3130718)
def pigment(name,rgb):
    slot(name,'/Game/Survey/Geology/Scans/MI_'+name,rgb)
    return name
cold=pigment('BasaltBlock',(.063,.053,.052))
ochre=pigment('BeddedLedge',(.163,.104,.071))
rind=pigment('BrokenSlab',(.127,.087,.059))
grit=pigment('Talus',(.126,.115,.101))

def rough(label,verts,faces,mat):
    # Split before projection. The analytic tangent directions stay local to
    # each fracture even where the outcrop rolls through a vertical wall.
    import mathutils.geometry as equations
    tris=[]
    for f in faces:
        if len(f)==3:tris.append(f)
        elif len(f)==4:tris.extend(((f[0],f[1],f[2]),(f[0],f[2],f[3])))
        else:
            pts=[Vector(verts[i]) for i in f]
            choices=equations.tessellate_polygon([pts])
            tris.extend(tuple(f[i] for i in face) for face in choices)
    o=shop.object_from_faces(label,verts,tris,mat,scale=1.)
    for e in o.data.edges:e.use_edge_sharp=False
    bm=bmesh.new()
    bm.from_mesh(o.data)
    for e in bm.edges:e.smooth=e.calc_face_angle(0.)<.52
    bm.to_mesh(o.data);bm.free()
    o.data.update()

def cap(label,x,y,z,rx,ry,lift,material,angle=0.,stiff=False,sides=8):
    turn=rand.uniform(0.,tau)
    theta=[turn+tau*(i+rand.uniform(-.16,.16))/sides for i in range(sides)]
    radii=[rand.uniform(.73,1.14) for t in theta]
    tilt=[rand.uniform(-.14,.11) for t in theta]
    layers=[(-.61,.88),(.04,1.),(.58,.91),(.88,.7)] if not stiff else [(-.89,.86),(.52,.95),(.87,1.),(1.,.87)]
    verts=[];faces=[]
    for h,w in layers:
        for i,t in enumerate(theta):
            r=radii[i]*w*rand.uniform(.94,1.07)
            u,v=(r*cos(t)+.071*h)*rx,(r*sin(t)-.083*h)*ry
            top=z+lift*(h+tilt[i]+.112*cos(t)+rand.uniform(-.033,.023))
            verts.append((x+u*cos(angle)-v*sin(angle),y+v*cos(angle)+u*sin(angle),top))
    for j in range(len(layers)-1):
        for k in range(sides):
            a=j*sides+k;b=j*sides+(k+1)%sides
            faces.append((a,b,b+sides,a+sides))
    for i,h in ((0,-.63),(len(layers)-1,1.014)):
        pivot=len(verts)
        verts.append((x+.074*rx*h,y-.097*ry*h,z+h*lift))
        for k in range(sides):faces.append((pivot,i*sides+k,i*sides+(k+1)%sides))
    rough(label,verts,faces,material)

def shelf(name,length,depth,count,height,material):
    # A continuous step retreats along strike, above a separate oxidised seam.
    # Both ends feather into the shoulder. The subgrade reaches below zero.
    verts=[];faces=[]
    n=7
    phase=rand.uniform(0.,tau)
    for i in range(count+1):
        u=i/count
        angle=phase+u*7.3
        strength=.27+.69*sin(pi*u)+.142*sin(angle*1.87)
        x=(u-.5)*length
        w=depth*(.72+.19*sin(angle)+rand.uniform(-.07,.1))
        h=height*strength
        y=depth*(.15*cos(angle*1.51)+.12*sin(3*angle))
        # One flank has stripped bedding. The lee edge vanishes in gravel.
        for k,(v,z) in enumerate(((-.36,-height*.55),(-.46,.24*h),(-.41,.74*h),(-.288,h),
                    (.07,.88*h),(.518,.046*h),(.32,-.58*height))):
            verts.append((x+rand.uniform(-.044,.044)*length/count,y+w*(v+rand.uniform(-.042,.042)),
                          z+h*rand.uniform(-.072,.074)))
    for j in range(count):
        for k in range(n):
            a=j*n+k;b=j*n+(k+1)%n
            faces.append((a,b,b+n,a+n))
    # End caps fan in the local vertical plane.
    for i in (0,count):
        pivot=len(verts)
        verts.append(tuple(sum(verts[i*n+j][k] for j in range(n))/n for k in range(3)))
        for k in range(n):faces.append((pivot,i*n+k,i*n+(k+1)%n))
    rough(name,verts,faces,material)
