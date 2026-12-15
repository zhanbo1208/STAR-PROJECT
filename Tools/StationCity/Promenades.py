"""Repeating infill for the public paths from the garden to the keel."""
from math import cos,sin,pi
from Ginkgo import Model
import GinkgoLayout as L


def colonnade():
    # Brass plant rails leave the continuous handrail, overhead signs and the
    # 2.75 m centre aisle clear in every exchange bay.
    m=Model(331)
    d=L.link_length
    for i in range(6):
        x=d*((i+.5)/6-.5)
        for t in (-1,1):
            y=1.496*t
            m.b(x,y,2.412,2.896,.142,.213,"sea",False,.032)
            for z in (2.301,2.521):
                m.b(x,y-t*.063,z,2.943,.036,.025,"brass")
            m.b(x,y,1.619,2.051,.055,1.209,"walnut")
            for j in range(14):
                m.b(x-.942+j*.145,t*1.451,1.66,.033,.038,1.218,"cedar")
            for k in range(4):
                m.b(x,t*1.442,1.193+.31*k,2.106,.043,.033,"oak")
            for k in (-1,1):
                u=x+k*1.281
                m.cylinder(u,1.448*t,[(1.395,.081),(1.45,.091),(1.932,.091),(1.971,.074)],"lamp",12)
                for z in (1.392,1.969):m.b(u,t*1.457,z,.185,.192,.072,"bronze")
            for k in range(10):
                m.b(x-1.625+k*.359,t*.93,3.079,.082,.749,.061,"oak")
    return m


def arbor():
    # One clear span of the glass park looking out towards Crossline A.
    m=Model(183)
    for j in range(17):
        y=-3.096+j*.387
        m.b(91.666,y,3.884,3.994,.173,.097,"oak",False,.019)
        for x in (89.863,93.436):
            m.b(x,y,3.855,.191,.201,.134,"bronze")
    for x in (89.96,93.18):
        m.b(x,0,3.93,.213,6.58,.321,"sea")
        m.b(x,0,3.769,.081,6.561,.041,"lamp")
        m.b(x,0,3.782,.206,6.56,.027,"brass")
    for i in (-1,1):
        m.b(91.66,i*2.706,3.758,3.432,.151,.151,"walnut")
        for z,r in ((3.72,.071),(3.627,.041)):
            m.strip((90.494,i*2.706,z),(92.91,i*2.706,z),r,"lamp" if r<.06 else "bronze")
    for s in (-1,1):
        m.b(89.848,3.19*s,4.941,.119,.184,2.387,"sea")
    return m


def bazaar():
    m=Model(896)
    for index,(x,y) in enumerate(((91.47,-33.),(91.47,-21.5),(91.05,-10.),(91.05,1.5),(91.73,13.),(91.73,23.16))):
        # The doorway labels face +X and must remain legible from the centre.
        for s in (-1,1):
            h=4.152
            v=y+s*2.626
            m.b(x+.33,v,2.052,.247,.273,4.104,"walnut")
            for z in (.234,2.76,4.021):m.b(x+.33,v,z,.327,.304,.098,"brass")
            m.b(x+1.298,v,h,2.485,.142,.163,"oak")
            m.strip((x+.531,v,2.692),(x+1.985,v,4.142),.049,"copper",10)
            m.b(x+1.946,v,3.961,.055,.055,.452,"bronze")
            for z,r,mat in [(3.258,.171,"bronze"),(3.32,.159,"lamp"),(3.68,.188,"bronze")]:
                m.cylinder(x+1.946,v,[(z,r),(z+(.359 if mat=="lamp" else .081),r)],mat,18)
            for t in range(8):
                m.b(x+1.946+.166*cos(t*pi/4),v+.166*sin(t*pi/4),3.495,.019,.021,.383,"bronze")
        for i in range(3):
            def cloth(u,v):
                return (x+.153+2.635*u,y-2.926+(i+v)*1.95,5.141-.919*u-.212*sin(u*pi)-.086*sin(v*pi))
            m.patch(14,9,cloth,"clay" if index>1 else "sea",2.67,1.95)
            m.tube([cloth(u/16,0) for u in range(17)],.023,"brass",6)
            m.tube([cloth(1,v/12) for v in range(13)],.031,"oak",6)
        # Freestanding china stalls fit in the solid pier between pairs of doors.
        if index<2:continue
        v=y-3.873 if index%2==0 else y+3.873
        m.b(x+.211,v,1.76,.195,2.094,3.536,"walnut")
        m.b(x+.532,v,.536,.918,2.094,1.026,"cedar",True,.039)
        for k in range(11):
            m.b(x+.994,v-.946+.189*k,.531,.041,.048,.945,"oak")
        for j in range(4):
            z=1.056+j*.562
            m.b(x+.581,v,z,1.038,2.132,.082,"oak",False,.022)
            m.b(x+1.05,v,z-.062,.042,2.032,.041,"lamp")
            for k in range(5):
                r=m.r.uniform(.117,.168)
                u,w=x+.787,v+(k-2)*.386
                glaze=m.r.choice(("jade","ceramic","porcelain","sea","chalk"))
                profile=[(.041,.72),(.081,.73),(.14,.964),(.269,1.057),(.343,.964),(.411,.49),(.458,.464),
                         (.476,.529),(.493,.456),(.488,.346),(.412,.396),(.32,.812)]
                if (j+k)%3==0:
                    profile=[(.044,.531),(.071,.572),(.148,.996),(.226,1.11),(.237,.997),(.166,.896),(.118,.618)]
                m.cylinder(u,w,[(z+h,r*a) for h,a in profile],glaze,24)
                m.hoop(u,w,z+.137,r*.947,.007,"brass",segments=28)
        m.hit(x+.584,v,1.766,1.037,2.082,3.46)
    return m
