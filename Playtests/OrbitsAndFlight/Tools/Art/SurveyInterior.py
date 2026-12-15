"""Measure luggage, seat returns and footwell features in the crew compartment."""
from pathlib import Path
import sys, json
import numpy as np
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

def find(label):
    return sorted((obj for obj in bpy.data.objects if obj.name.split('.')[0]==label and obj.type=='MESH'),
                  key=lambda obj: tuple(round(q,5) for q in obj.matrix_world@(sum(map(Vector,obj.bound_box),Vector())/8.)))
def pts(ob):
    return [ob.matrix_world@v.co for v in ob.data.vertices]
def bounds(ob):
    v=np.asarray(pts(ob),dtype=np.float64)
    return np.round(np.r_[v.min(0),v.max(0)]*1000,2).tolist()
def bvh(ob):
    return BVHTree.FromPolygons(pts(ob),[tuple(p.vertices) for p in ob.data.polygons])
def separation(a,b):
    dist=lambda tree,points:min(tree.find_nearest(p)[3] for p in points)
    at=bvh(a);bt=bvh(b)
    if at.overlap(bt):return 0.
    return round(min(dist(at,pts(b)),dist(bt,pts(a)))*1000,2)
def edges(ob):
    return len(ob.data.edges)*2-sum(len(p.vertices) for p in ob.data.polygons)
if __name__=='__main__':
    dest=Path(sys.argv[-1])
    bags,webs,trays,lips,rollers=map(find,('Soft specimen carrier','Carrier restraining web','Carrier cradle base',
                                            'Canvas turnback closure flap','Cam spindle'))
    assert all(len(g)==3 for g in (bags,webs,trays,lips,rollers))
    record={'metres_to_mm':1000,'bag_cradles':[],'bounds_mm':{}}
    for bag,belt,base,flap,spindle in zip(bags,webs,trays,lips,rollers):
        row=dict(carrier=bounds(bag),clamp_mm=separation(bag,base),hem_gap_mm=separation(flap,bag),
                 unpaired_edges=edges(flap),strap_base_gap_mm=separation(belt,base),
                 strap_cam_gap_mm=separation(belt,spindle),roller_delta_z_mm=round(abs((spindle.matrix_world.to_3x3()@Vector((0,0,1))).z)*spindle.dimensions.z*1000,2))
        print(row)
        record['bag_cradles'].append(row)
    for name in ('Pilot side console casting','Pilot seat track','Seat pan','Head support','Pilot back','Seat side bolster',
                 'Seat-back cushion rib','Pilot footwell','Pressure cabin deck','Rounded locker door','Aft lining overhead',
                 'Pressed aluminium inner sidewall','Heel pan','Armrest cushion','Seat harness return','Control pedestal',
                 'Deck runner','Rudder pedal back','Pilot shoulder pad','Pilot side console','Cockpit floor',
                 'Console lower equipment cabinet','Seat rail load bearing tunnel'):
        record['bounds_mm'][name]=[bounds(x) for x in find(name)]
    dest.write_text(json.dumps(record,indent=1)+'\n')
    print(dest.name,'measured',sum(len(v) for v in record['bounds_mm'].values()),'fittings')
