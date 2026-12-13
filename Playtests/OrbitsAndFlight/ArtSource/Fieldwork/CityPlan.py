"""Surveyed street and lease boundaries in the tangent plane of Meridian Express.
Run with CPython. The generated plan uses metres east/north from Civic Commons.
"""
import csv
import math
import random
from collections import Counter
from pathlib import Path

root=Path(__file__).resolve().parents[2]
# A frontage bears the direction of the existing tram cut, drainage run or yard.
# Each entry is east, distance from tracks, bearing, district, typical frontage and depth.
# 0 first permanent courts, 1 civic, 2 housing, 3 service, 4 freight, 5 science.
north=[
 (-4360, 596, 9,4,318,185),(-2730,912,21,3,217,168),(-1420,380,-4,0,142,124),(136,564,0,1,176,162),
 (1660,950,-14,2,165,148),(3102,529,6,3,236,152),(4400,1250,-22,4,306,212),
 (-3620,2490,-14,2,187,166),(-2044,2264,30,5,196,211),(-625,1913,11,2,160,125),
 (631,2358,-27,3,242,169),(2525,2247,38,1,169,154),(3810,2885,16,2,219,161),
 (-2671,4044,16,4,339,181),(-1110,3428,-18,2,157,144),(262,4020,7,5,185,169),
 (2019,3768,-10,4,357,240),(3367,4264,38,3,229,161)]
south=[
 (-4382,720,-7,3,242,170),(-3312,565,15,5,230,182),(-1894,720,-24,2,164,162),
 (-450,481,0,0,152,126),(990,462,-3,1,194,161),(2341,838,14,4,323,181),
 (4022,470,4,3,254,160),(-3931,2257,-18,4,315,212),(-2597,2195,9,1,175,166),
 (-1053,1969,26,3,201,158),(604,2005,-27,2,144,153),(2021,2144,9,5,167,203),
 (3724,1900,-28,3,216,196),(-3423,3787,5,3,259,163),(-1648,3360,-14,4,319,195),
 (-478,4108,10,5,189,162),(1211,3867,34,2,178,141),(2903,3501,-16,4,321,214),
 (4590,3511,18,3,243,187)]
def clip(poly,nx,ny,k):
    if not poly:return []
    out=[]
    for p,q in zip(poly[-1:]+poly[:-1],poly):
        a=p[0]*nx+p[1]*ny-k
        b=q[0]*nx+q[1]*ny-k
        if (a<0)!=(b<0):
            t=a/(a-b)
            out.append((p[0]+t*(q[0]-p[0]),p[1]+t*(q[1]-p[1])))
        if b<=0:out.append(q)
    return out

def cell(layout,index):
    x,y=layout[index][:2]
    poly=[(-4985.,110.),(4985.,110.),(4985.,4625.),(-4985.,4625.)]
    for j,(a,b,*_) in enumerate(layout):
        if j==index:continue
        dx,dy=a-x,b-y
        poly=clip(poly,dx,dy,(a*a+b*b-x*x-y*y)*.5)
    return poly

def extent(poly,y):
    xs=[]
    for (ax,ay),(bx,by) in zip(poly[-1:]+poly[:-1],poly):
        if abs(by-ay)>1e-7 and min(ay,by)-1e-5<=y<=max(ay,by)+1e-5:
            xs.append(ax+(bx-ax)*(y-ay)/(by-ay))
    if not xs:raise ValueError(y)
    return min(xs),max(xs)

def tiers(width,average,rng):
    n=max(1,round(width/average))
    sizes=[rng.uniform(.72,1.31) for _ in range(n)]
    return [width*s/sum(sizes) for s in sizes]
def axes(angle):
    a=math.radians(angle)
    return (math.cos(a),math.sin(a)),(-math.sin(a),math.cos(a))
def span(size,axis):
    x,y=size[:2]
    u,v=axes(size[4])
    c=x*axis[0]+y*axis[1]
    h=.5*sum(abs(axis[0]*a+axis[1]*b)*w for (a,b),w in zip((u,v),size[2:4]))
    return c-h,c+h
def clear(a,b,pad):
    if abs(a[0]-b[0])>.51*(a[2]+a[3]+b[2]+b[3])+pad or abs(a[1]-b[1])>.51*(a[2]+a[3]+b[2]+b[3])+pad:return True
    for axis in axes(a[4])+axes(b[4]):
        a0,a1=span(a,axis)
        b0,b1=span(b,axis)
        if a1+pad<=b0 or b1+pad<=a0:return True
    return False
def sections():
    rng=random.Random(72917)
    lots=[]
    roads={}
    for side,layout in ((1,north),(-1,south)):
        for j,(x,y,angle,zone,width,depth) in enumerate(layout):
            polygon=cell(layout,j)
            for a,b in zip(polygon[-1:]+polygon[:-1],polygon):
                if abs(a[0])>4980 and abs(b[0])>4980:continue
                if min(a[1],b[1])>4620 or max(a[1],b[1])<111:continue
                seg=tuple(sorted((round(p[0],2),round(side*p[1],2)) for p in (a,b)))
                if math.dist(*seg)>16:roads[seg]=22.
            (c,s),_=axes(angle)
            def transform(a,b):
                return (x+a*c-b*s,side*(y+a*s+b*c))
            local=[((a-x)*c+(b-y)*s,(b-y)*c-(a-x)*s) for a,b in polygon]
            low,high=(fn(p[1] for p in local) for fn in (min,max))
            edge=low+13
            for row,d in enumerate(tiers(high-low-26,depth,rng)):
                left0,right0=extent(local,edge)
                left1,right1=extent(local,edge+d)
                start=max(left0,left1)+14.
                end=min(right0,right1)-14.
                if end-start>82:
                    v=edge+.5*d
                    alley=9 if zone==0 else 12 if zone!=4 else 17
                    if row%4==2:alley+=5
                    # Extend the collector to its two real arterial junctions.
                    if edge>low+16:
                        roads[transform(left0,edge),transform(right0,edge)]=alley*.86
                    else:
                        roads[transform(left0,edge),transform(right0,edge)]=alley*.70
                    # Feed the last frontage from the next street, leaving the
                    # length of the yards unbroken for sidings and loading.
                    if row%3==0 and zone!=4:
                        roads[transform(start,edge),transform(start,edge+d)]=6.6
                    for col,w in enumerate(tiers(end-start,width,rng)):
                        u=start+w*.5
                        east,northing=transform(u,v)
                        rad=math.hypot(east/4950,northing/4580)
                        theta=math.atan2(northing,east)
                        margin=.054*math.sin(theta*3+.4)+.041*math.cos(theta*7)+.033*math.sin(theta*13-.2)
                        # Low density parcels follow fingers along the freight yards and terminal outfalls.
                        threshold=rad-margin+.085*rng.uniform(-1.,1.)-(.032 if zone==4 else 0.)
                        priority=side*(j+1)
                        lots.append((east,northing,w-alley,d-alley,angle*side,zone,priority,row,col,threshold))
                        start+=w
                edge+=d
    return lots,roads

def choose(lots):
    def rank(p):
        x,y,w,d,a,z,ward,row,col,r=p
        edge=max(abs(x)/4930.,abs(y)/4550.)
        phase=math.sin(.00234*x-.00143*y)+.5*math.sin(.0051*x+.0042*y)
        # Leave the head of each wash and the outer flanks of the ridges unpaved.
        penalty=max(0.,edge-.842)*(.51+.32*phase)
        return r+penalty
    selected=[]
    area=0.
    # Preserve the land allocation of the surveyed 55.558 km² city, including
    # the small loss when the pavement is tilted onto the local grade.
    allocation=55_561_600.
    for record in sorted(lots,key=rank):
        selected.append(record)
        area+=record[2]*record[3]
        if area>=allocation:break
    factor=allocation/area
    result=[]
    bins={}
    for x,y,w,d,a,z,ward,row,col,r in selected:
        p=(round(x,3),round(y,3),round(w,3),round(d*factor,3),a,z,ward,row,col)
        i,j=math.floor(x/310.),math.floor(y/310.)
        for k in range(i-2,i+3):
            for l in range(j-2,j+3):
                for old in bins.get((k,l),[]):
                    assert clear(p,old,.01),(p,old)
        bins.setdefault((i,j),[]).append(p)
        result.append(p)
    return sorted(result,key=lambda p:p[6:])

def roads_near(roads,parcels):
    survey=[]
    points=[p[:2] for p in parcels]
    for s in (-1.,1.):
        for (a,b),width in list(roads.items()):
            if width!=22.:continue
            for x,y in (a,b):
                if abs(y-110*s)<.01:
                    roads[(x,y),(x,93*s)]=18.
        # Service spines flank the track. Keep the beacon base clear.
        if s<0:roads[(-4860.,s*93.),(4850.,s*93.)]=17.
        else:
            roads[(-4860.,93.),(-121.,93.)]=17.
            roads[(121.,93.),(4850.,93.)]=17.
    for (a,b),width in roads.items():
        sections=max(1,round(math.dist(a,b)/110.))
        def step(n):
            return tuple(round(p+(q-p)*n/sections,3) for p,q in zip(a,b))
        for k in range(sections):
            p,q=step(k),step(k+1)
            if min(math.dist(p,d) for d in points)>min(354.,236.+width*4):continue
            survey.append((*p,*q,round(width,2)))
    return survey

if __name__=='__main__':
    lots,roads=sections()
    parcels=choose(lots)
    import ServiceSurvey
    network=ServiceSurvey.through(roads_near(roads,parcels),parcels)
    size=sum(row[2]*row[3] for row in parcels)
    assert 55560000<size<55562000 and len(parcels)>1500
    file=root/'Content/SurveyData/MeridianDistricts.csv'
    with file.open('w',newline='',encoding='ascii') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(('type','east_m','north_m','width_or_end_east_m','depth_or_end_north_m','bearing_or_road_width','use','district','terrace','frontage'))
        out.writerows(('P',*row) for row in parcels)
        out.writerows(('R',*row) for row in network)
    ServiceSurvey.network()
    print('Developed',len(parcels),round(size*.000001,6),'km2. Road spans',len(network),'uses',dict(Counter(p[5] for p in parcels)))
