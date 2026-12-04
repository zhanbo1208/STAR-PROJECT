"""Compare two manifests exported by StarProject.Freight.Catalog on the same terrain."""
from pathlib import Path
import json
import math
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

baseline, current = (Path(arg) for arg in sys.argv[1:3])
catalogs = [json.loads(path.read_text(encoding="utf-8-sig")) for path in (baseline, current)]
radius = 1500.
def xyz(lat, lon):
    return np.stack((np.cos(lat)*np.cos(lon), np.cos(lat)*np.sin(lon), np.sin(lat)), axis=-1)

def coverage(sites):
    vectors = xyz(*np.radians([[s[k] for s in sites] for k in ("lat","lon")]))
    mutual = vectors @ vectors.T
    np.fill_diagonal(mutual,-2.)
    near = radius*np.arccos(np.clip(mutual.max(axis=1),-1,1))
    # Independent equal-solid-angle measurement: midpoint in sin(latitude)
    # and longitude. Batch rows to keep memory independent of map resolution.
    lon = np.radians(np.arange(-179.5,180.))
    gaps = []
    for z in (np.arange(180)+.5)/90.-1.:
        points = xyz(np.full(lon.shape,math.asin(z)),lon)
        gaps.extend(radius*np.arccos(np.clip((points @ vectors.T).max(axis=1),-1,1)))
    return dict(count=len(sites),north=sum(s["lat"]>=0 for s in sites),probes=len(gaps),
                nearest_km=dict(min=float(near.min()),median=float(np.median(near)),max=float(near.max()),
                                closest=sites[near.argmin()]["id"],most_isolated=sites[near.argmax()]["id"]),
                distance_to_nearest_site_km=dict(mean=float(np.mean(gaps)),p95=float(np.percentile(gaps,95)),max=float(max(gaps))),
                cell_area_km2=4*math.pi*radius**2/len(gaps))

def identity(sites):
    return {(s["id"],s["hub"],s["district"],s["scale"]) for s in sites}
assert len(catalogs[0])==len(catalogs[1])==len(identity(catalogs[1])) and identity(catalogs[0])==identity(catalogs[1])
stats=list(map(coverage,catalogs))
dest=current.parent
(dest/"coverage.json").write_text(json.dumps(dict(previous=stats[0],current=stats[1]),indent=2),encoding="utf-8")

im=Image.new("RGB",(1920,812),"#11212b")
d=ImageDraw.Draw(im)
def font(n):
    for name in ("C:/Windows/Fonts/msyh.ttc","DejaVuSans.ttf"):
        try:return ImageFont.truetype(name,n)
        except OSError:pass
    return ImageFont.load_default(size=n)
def label(x,y,s,size,fill="#e4eeed"):
    d.text((x,y),s,font=font(size),fill=fill)
def hammer(lat,lon,cx):
    a,b=map(math.radians,(lat,lon))
    z=math.sqrt(1+math.cos(a)*math.cos(b/2))
    return cx+435*math.cos(a)*math.sin(b/2)/z,392-217.5*math.sin(a)/z
palette=["#61d3cb","#edb15d","#c89cb9","#9dc87e","#85b8ed","#bf9fee"]
label(54,30,"Meridian 地表货运站点分布",42)
label(56,94,"等面积投影    ·    同一主场景与 162 个站号    ·    行星平均半径 1,500 km",23,"#abc2cc")
for sites,stat,cx,title in zip(catalogs,stats,(482,1437),("迁址前","迁址后")):
    label(cx-434,139,title,29)
    d.ellipse((cx-435,174.5,cx+435,609.5),fill="#1a3240",outline="#5a7481",width=2)
    for lat in range(-60,61,30):
        d.line([hammer(lat,lon,cx) for lon in range(-180,181,2)],fill="#385261",width=1)
    for lon in range(-150,151,30):
        d.line([hammer(lat,lon,cx) for lat in range(-90,91,2)],fill="#385261",width=1)
    for s in sorted(sites,key=lambda s:s["scale"]=="Regional freight"):
        x,y=hammer(s["lat"],s["lon"],cx)
        color=palette[(int(s["hub"].split("-")[1])-1)%len(palette)]
        if s["scale"]=="Regional freight":
            d.polygon([(x,y-8),(x+8,y),(x,y+8),(x-8,y)],fill=color,outline="#faf4dd",width=2)
        elif s["scale"]=="Medium mine": d.rectangle((x-4,y-4,x+4,y+4),fill=color)
        else: d.ellipse((x-3.5,y-3.5,x+3.5,y+3.5),fill=color)
    near=stat["nearest_km"]
    label(cx-433,632,f"最近邻中位数   {near['median']:.1f} km",25)
    label(cx-433,682,f"陆地上 95% 的采样点距最近站点不超过   {stat['distance_to_nearest_site_km']['p95']:.1f} km",20,"#bdd0d5")
label(53,752,"◆  区域货运站       ■  中型矿站       ●  小型矿站        颜色表示货运归属区。距离取球面大圆弧长，覆盖率使用 64,800 个等面积采样点。",20,"#c6d7d9")
im.save(dest/"coverage-comparison.png")
print(json.dumps(stats,ensure_ascii=False))
