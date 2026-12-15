"""Geometry checks for the two landings. Can run without Blender before export."""
from pathlib import Path
import re
from math import radians,sin

root=Path(__file__).resolve().parents[2]
header=(root/"Source/StarProject/GinkgoStreet.h").read_text("utf8")
def length(name):
    return float(re.search(r"\b"+name+r"=(-?[\d.]+)\s*[,;]",header)[1])

track=length("LocalRailX")
cars=(length("FirstCarY"),length("SecondCarY"))
offset=length("DoorOffset")
door=length("DoorHalf")
floor=length("LocalFloor")
cx=length("CommonsX")
cy=cars[0]-offset
end=length("RailEndY")
cross=length("CrossingY")
link_half=length("LinkHalf")
link_length=length("BayLength")
garden=length("GardenX")
stair=tuple(length("Stair"+i) for i in ("X0","X1","Y0","Y1"))
seats=(cy-4.62,cy+4.62)
stops=[c+d for c in cars for d in (-offset,offset)]

def rect(x,y,w,h):
    return (x-w/2,x+w/2,y-h/2,y+h/2)

commons=rect(cx,cy,length("ClearWidth"),length("ClearLength"))
east=rect(garden,0,length("GardenWidth"),length("GardenLength"))
route=[(track,cy),(cx,cy),(cx,cross),(22.32,cross),(22.32,-25.2)]
def intersects(a,b):
    return (a[1]>b[0] and a[0]<b[1] and a[2]<b[3] and a[3]>b[2])

def check():
    """Room to turn, a continuous escape lane and no track in the cross aisle."""
    assert abs(stair[1]-stair[0]-24*.28)<.0001 and abs(length("ServiceDrop")-24*.175)<.0001
    assert cars[0]-8.75>end+.60 and cars[1]-cars[0]>2*8.75+.40
    assert door*2>=1.90 and floor<.20
    assert (track-1.66)-commons[1]>2.
    keepouts=[commons,rect(14.88,3.15,1.91,36.9),rect(16.76,cross,12.4,3.40),
              rect(22.31,-22.0,1.30,8.5)]
    keepouts.extend(rect(13.37,y,4.90,1.90) for y in stops)
    fixed=[stair,(.5,8.65,-29.,29.),(15.88,19.1,end,29.)]
    fixed.extend(rect(8.976,y,.81,3.74) for y in seats)
    for reserved in keepouts:
        for obj in fixed:
            assert not intersects(obj,reserved),(obj,reserved)
    assert east[0]>98.45+1.14+.65 and east[1]<104.5-.35
    assert abs(17.-1948.*sin(radians(1.75-1.2)))<2.
    print("Street commons",commons,"area",round(length("ClearWidth")*length("ClearLength"),2))
    print("Corridor between reserved area and train %.2fm. Cross aisle %.2fm from rail end."%
          (track-1.66-commons[1],end-cross))
    print("Doors:",stops,"stair landing %.2fm across"%(23.067-stair[1]))
    print("Garden A landing",east,"in its own tangent frame")
    print("Checked",len(keepouts),"clear zones against",len(fixed),"obstacle envelopes")

def verify_mesh(name,m):
    """After construction, test actual exported hulls and vertices against the reserve."""
    if name in ("Platform","Commons","Exchange"):
        opening=rect(23.15,cross,.67,2.75) if name!="Exchange" else rect(0,0,link_length,2.75)
        for (x,y,z),(w,d,h) in m.colliders:
            if z+h/2>.06 and z-h/2<2.55:
                assert not intersects(rect(x,y,w,d),opening),(name,x,y,z)
    if name not in ("Platform","Commons","Coach","GardenGate"):return
    zone=east if name=="GardenGate" else commons
    height=2.52 if name=="GardenGate" else 2.70
    origins=[(track,y) for y in cars] if name=="Coach" else [(0,0)]
    for ox,oy in origins:
        for (x,y,z),(w,d,h) in m.colliders:
            if z+h/2>.06 and z-h/2<height:
                assert not intersects(rect(x+ox,y+oy,w,d),zone),(name,x,y,z)
        for x,y,z in m.vertices:
            if .077<z<height:
                assert not (zone[0]<x+ox<zone[1] and zone[2]<y+oy<zone[3]),(name,x,y,z)
    print("CLEAR",name,len(m.vertices),"vertices",len(m.colliders),"hulls",flush=True)

if __name__=="__main__":check()

def line_check():
    from math import cos, pi
    # Local dimensions at the common station tangent. All cutouts are inside
    # a single 0.5 degree flat. Keep legacy rooms at the 3-degree bay centres.
    radius=1948.
    for i in range(int(length("Stops"))):
        a=length("Bearing")+3*length("BayStep")*i
        limits=[radius*sin(radians(edge-.9)) for edge in (0,.5)]
        assert limits[0]<stair[2]<stair[3]<limits[1]
        assert a+.9<63
        if i:
            x=length("WestStair")
            assert x>3.6 and x+stair[1]-stair[0]+2.9<track-2.0
            # Footprint at street level, measured from the nearest address.
            near=radius*sin(radians(length('Bearing')))-32
            far=near+21
            assert 12<near<far<radius*sin(radians(1.5-.048))
        print(f"L0{i+1}  A{22+i*int(length('BayStep'))}W  {a:.1f} deg  cut {limits[0]:.2f}..{limits[1]:.2f}")
    r=radius+4.2-length("Plinth")
    # Worst case at the far end of the rigid pair between ring chords.
    assert (r*r+(max(cars)+8.84)**2)**.5-r<.12
    assert track-1.81>15.64 and track+1.66<19.45
    assert all(b-a>4.18 for a,b in zip(stops,stops[1:]))
    print(f"West local: {4*r*pi/12:.1f} m, 4 intervals, door and bore clearances OK")

if __name__=="__main__":line_check()
