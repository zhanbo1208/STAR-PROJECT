"""Compare supplied reference pixels with masks rendered by the packaged center survey."""
from pathlib import Path
import argparse
import json
import cv2
import numpy as np


def plan_reference(ref):
    a = cv2.imread(str(ref/"image-1.png"))
    # The isolated olive plain varies by only a few digital levels. Connected
    # components separate the building from the detached circular tank farms.
    plain = np.median(a[45:65,360:460].reshape(-1,3),axis=0)
    foreground = np.linalg.norm(cv2.blur(a,(3,3)).astype(float)-plain,axis=2)>15
    mask = cv2.morphologyEx(foreground.astype("uint8"),cv2.MORPH_CLOSE,np.ones((5,5),np.uint8))
    contours,_ = cv2.findContours(mask,cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_SIMPLE)
    body=max(contours,key=cv2.contourArea)
    result=np.zeros(mask.shape,np.uint8)
    cv2.drawContours(result,[body],-1,255,cv2.FILLED)
    return result


def iou(a,b):
    return float(np.sum((a>0)&(b>0))/np.sum((a>0)|(b>0)))


def crown(ref,side,evidence,code):
    # Blind manual outline of the visible fin on reference 4. The narrow mast is
    # included, the lower podium and cockpit HUD are outside this elevation cut.
    polygon=np.array([(823,245),(903,119),(1088,116),(1092,116),(1095,108),(1104,110),
                      (1105,75),(1113,75),(1110,241),(1091,244)],np.int32)
    a=np.zeros((927,1762),np.uint8);cv2.fillPoly(a,[polygon],255)
    # Orthographic shot is 100 m across 900 pixels. Cut at the observed main
    # gallery sill (33.5 m), before registration. Fit only width and translation.
    # Exclude the gallery's projecting top lip and the subpixel silhouette of
    # its cap. This plane is 27 cm above the 33.53 m crown-to-gallery joint.
    ycut=int(np.floor(300+(49.5-33.80)*9-.5))
    b=side.copy();b[ycut+1:]=0
    n,lab,stats,_=cv2.connectedComponentsWithStats(b)
    # The external lightning rod can be a disconnected piece at the sill cut.
    for j in range(1,n):
        if stats[j,cv2.CC_STAT_AREA]<18:b[lab==j]=0
    x,y,w,h=cv2.boundingRect(b);rx,ry,rw,rh=cv2.boundingRect(a)
    scale=rw/w
    M=np.array([[scale,0,rx-x*scale],[0,scale,ry+rh-(y+h)*scale]])
    fitted=cv2.warpAffine(b,M,(a.shape[1],a.shape[0]),flags=cv2.INTER_NEAREST)
    if code=="RF-01":
        img=cv2.imread(str(ref/"image-4.png"))
        for mask,color in ((a,(90,210,255)),(fitted,(250,158,65))):
            contours,_=cv2.findContours(mask,cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_SIMPLE)
            cv2.drawContours(img,contours,-1,color,1)
        cv2.imwrite(str(evidence/"crown-overlay.png"),img[60:258,797:1134])
    return iou(a,fitted)


def motion(evidence,code,view):
    prefix=evidence/f"{code}-v{view}"
    read=lambda p:cv2.imread(str(p),cv2.IMREAD_GRAYSCALE)
    mask=read(str(prefix)+"-mask.png")
    inside=cv2.erode(mask,np.ones((5,5),np.uint8))>0
    assert inside.sum()>20000
    frames=[read(str(prefix)+f"-{i:02}.png") for i in range(25)]
    # Warp using the measured projection of the fixed perspective lens; there
    # is no optical-flow fit that could erase a real switching material.
    h,w=mask.shape
    focal=.5*w/np.tan(np.deg2rad((46 if view==0 else 54)*.5))
    yy,xx=np.mgrid[:h,:w].astype("float32")
    xx=(xx+.5-w*.5)/focal;yy=(yy+.5-h*.5)/focal
    for i,a in enumerate(frames):
        shift=0 if i<5 else i-4 if i<15 else 24-i
        radians=np.deg2rad(shift*.12);c,s=np.cos(radians),np.sin(radians)
        den=c+s*xx
        mx=(focal*(c*xx-s)/den+w*.5-.5).astype("float32")
        my=(focal*yy/den+h*.5-.5).astype("float32")
        frames[i]=cv2.remap(a,mx,my,cv2.INTER_LINEAR)
    levels=frames[0][inside]
    assert np.percentile(levels,95)-np.percentile(levels,5)>20,"Camera did not resolve the lit building"
    assert (levels>4).mean()>.75,"Surface mask mostly covers empty or black pixels"
    inside[:,:26]=False;inside[:,-26:]=False
    arr=np.stack([a[inside] for a in frames]).astype("int16")
    fixed=np.abs(np.diff(arr[:5],axis=0))
    pairs=np.abs(arr[4:14]-arr[24:14:-1])
    # Adjacent compensated frames catch coherent, repeatable z-fighting during
    # the sweep, which alone would agree on the outward and returning passes.
    transit=np.abs(np.diff(arr[5:15],axis=0))
    # Three or more alternating excursions of >24/255 in the same material
    # texels are a flash candidate. A 3x3 opening discards isolated edge noise.
    aligned=np.stack(frames)
    def coherent(sequence):
        d=np.diff(sequence.astype("int16"),axis=0)
        switches=(((d[:-1]>24)&(d[1:]< -24))|((d[:-1]< -24)&(d[1:]>24))).sum(0)
        flicker=((switches>=3)&inside).astype("uint8")
        opened=cv2.morphologyEx(flicker,cv2.MORPH_OPEN,np.ones((3,3),np.uint8))
        n,_,stats,_=cv2.connectedComponentsWithStats(opened)
        return 0 if n<2 else int(stats[1:,cv2.CC_STAT_AREA].max())
    result={"pixels":int(inside.sum()),"static_flash_area":coherent(aligned[:5]),
            "moving_flash_area":coherent(aligned[5:15])}
    for name,d in (("static",fixed),("repeat",pairs),("moving",transit)):
        result[name+"_p99"]=float(np.percentile(d,99))
        result[name+"_over24"]=float(np.mean(d>24))
    return result


def distant(evidence,code,j):
    base=evidence/f"{code}-range{j}"
    get=lambda name:cv2.imread(str(base)+name,cv2.IMREAD_GRAYSCALE)
    mask=get("-mask.png")
    h,w=mask.shape
    baseline=(w/2-.5,h/2-.5)
    medians=[];controls=[];returns=[]
    images=[get(f"-{i}.png") for i in range(9)]
    for i,frame in enumerate(images):
        step=min(i,8-i);scale=1./(1.12-step*.06)
        moving=cv2.warpAffine(mask,cv2.getRotationMatrix2D(baseline,0.,scale),(w,h),flags=cv2.INTER_NEAREST)
        sample=cv2.erode(moving,np.ones((3,3),np.uint8))>0
        if sample.sum()<12:sample=moving>0
        assert sample.sum()>=12,"Distant center is unresolved"
        medians.append(float(np.median(frame[sample])))
        fixed=get(f"-control-{i}.png")
        controls.append(float(np.median(fixed[sample])))
        if i<4:returns.append(float(np.median(np.abs(frame[sample].astype(float)-images[8-i][sample]))))
    return {"silhouette_pixels":int((mask>0).sum()),"luminance":medians,
            "control_luminance":controls,"max_median_step":float(max(abs(np.diff(medians)))),
            "max_switch_step":float(max(abs(np.diff(np.array(medians)-controls)))),
            "max_fixed_lod_difference":float(max(abs(np.array(medians)-controls))),"same_distance_return":max(returns)}


def facade_landmarks(evidence):
    # Four exterior facade corners establish the perspective of each source
    # photograph. The emblem points are held out of this calibration.
    corners=np.float32([(0,0),(22.05/69.32,1),(1,1),(1,0)])
    observations={
        "reference_3": ([(1374,421),(1480,318.5),(1690,360),(1654,507)],
                        [(1571,412),(1599,378),(1632,386),(1645,429),(1611,460),(1581,451)]),
        "reference_4": ([(826,245),(904,119),(1091,117),(1083,239)],
                        [(1023,182),(1034,150),(1064,149),(1078,180),(1061,211),(1037,214)]),
        "reference_5": ([(669,241),(610,134.3),(533.3,123),(538.3,202.3)],
                        [(544,161),(548,145),(560.3,147.3),(570,166.7),(563.3,189.7),(550.7,187)])}
    def span(points):
        lo,hi=points.min(0),points.max(0)
        return (lo+hi)*.5,hi-lo
    refs={}
    for key,(edge,mark) in observations.items():
        h=cv2.getPerspectiveTransform(np.float32(edge),corners)
        refs[key]=span(cv2.perspectiveTransform(np.float32([mark]),h)[0])
    img=cv2.imread(str(evidence/"RF-01-v0-00.png"))
    height,width=img.shape[:2]
    f=.5*width/np.tan(np.deg2rad(23.))
    eye=np.array([14.,132.,63.]);direction=np.array([0.,-132.,-22.])
    forward=direction/np.linalg.norm(direction);right=np.array([1.,0.,0.])
    # UE uses left-handed world axes. Up is the projection of radial +Z.
    up=np.array([0.,forward[2],-forward[1]])
    def project(x,y,z):
        delta=np.array([x,y,z])-eye;d=delta@forward
        return (width/2+f*(delta@right)/d,height/2-f*(delta@up)/d)
    points=np.float32([project(x,.78,z) for x,z in ((-13.92,33.53),(8.13,65.2),(55.4,65.2),(55.4,33.53))])
    h=cv2.getPerspectiveTransform(points,corners)
    # Constrain hue detection to the physically independent badge panel, not
    # the emblem outline. This leaves its center, size and shape free to vary.
    panel=np.int32([project(x,1.06,z) for x,z in ((33.,38.6),(33.,60.8),(54.,60.8),(54.,38.6))])
    roi=np.zeros((height,width),np.uint8);cv2.fillConvexPoly(roi,panel,255)
    hsv=cv2.cvtColor(img,cv2.COLOR_BGR2HSV)
    # Segment high-chroma paint separately from the lower-value alloy and the
    # desaturated white lamp pool before measuring its projected contour.
    gold=cv2.inRange(hsv,np.uint8([8,100,157]),np.uint8([40,255,255]))&roi
    cont,_=cv2.findContours(gold,cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_SIMPLE)
    shape=max(cont,key=cv2.contourArea)
    assert cv2.contourArea(shape)>650,"Emblem not resolved on the packaged facade"
    center,size=span(cv2.perspectiveTransform(shape.astype("float32"),h).reshape(-1,2))
    overlay=img.copy();cv2.polylines(overlay,[np.int32(points)],True,(255,160,60),2)
    cv2.drawContours(overlay,[shape],-1,(90,210,255),1)
    cv2.imwrite(str(evidence/"emblem-landmarks.png"),overlay)
    return {key:{"center_error_fraction":float(np.linalg.norm(center-pos)),
                 "reference_center":pos.tolist(),"game_center":center.tolist(),
                 "reference_span":wh.tolist(),"game_span":size.tolist()}
            for key,(pos,wh) in refs.items()}


def verify(ref,evidence):
    reference=plan_reference(ref)
    original=cv2.imread(str(ref/"image-1.png"))
    results={}
    for idx in range(1,7):
        code=f"RF-{idx:02}"
        top=cv2.imread(str(evidence/f"{code}-plan.png"),0)
        side=cv2.imread(str(evidence/f"{code}-side.png"),0)
        if top is None or side is None:raise ValueError("Missing live survey for "+code)
        results[code]={"plan_iou":iou(reference,top),"crown_iou":crown(ref,side,evidence,code),
                       "temporal":[motion(evidence,code,v) for v in (0,1)],
                       "lod_approaches":[distant(evidence,code,j) for j in range(3)]}
        if idx==1:
            for mask,color in ((reference,(80,210,255)),(top,(255,160,60))):
                contours,_=cv2.findContours(mask,cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_SIMPLE)
                cv2.drawContours(original,contours,-1,color,2)
            cv2.imwrite(str(evidence/"plan-overlay.png"),original)
    oblique=facade_landmarks(evidence)
    (evidence/"oblique-landmarks.json").write_text(json.dumps(oblique,indent=2),encoding="utf-8")
    (evidence/"measurements.json").write_text(json.dumps(results,indent=2),encoding="utf-8")
    for key,r in results.items():
        print(key,round(r["plan_iou"],4),round(r["crown_iou"],4),r["temporal"],r["lod_approaches"])
        assert min(r["plan_iou"],r["crown_iou"])>=.80,key+" structure"
        for v in r["temporal"]:
            assert max(v["static_p99"],v["repeat_p99"],v["moving_p99"])<=16,key+" temporal P99"
            assert max(v["static_over24"],v["repeat_over24"],v["moving_over24"])<.01,key+" temporal outliers"
            assert max(v["static_flash_area"],v["moving_flash_area"])<16,key+" coherent flash"
        for d in r["lod_approaches"]:
            assert max(d["max_switch_step"],d["max_fixed_lod_difference"])<=18 and d["same_distance_return"]<=8,key+" LOD flash"
    assert max(v["center_error_fraction"] for v in oblique.values())<.08,"Facade landmark position"


if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("reference",type=Path)
    p.add_argument("evidence",type=Path)
    args=p.parse_args()
    mask=plan_reference(args.reference)
    cv2.imwrite(str(args.evidence/"reference-plan.png"),mask)
    verify(args.reference,args.evidence)
