"""Render the packaged game's exported catalog. Usage: python Tools/FreightAtlas.py <evidence-directory>"""
from collections import Counter
from pathlib import Path
from statistics import median, quantiles
import html
import json
import math
import sys

root=Path(__file__).resolve().parents[1]
if (root/"Build/ImageTools").is_dir():
    sys.path.append(str(root/"Build/ImageTools"))
from PIL import Image, ImageDraw, ImageFont

folder=Path(sys.argv[1]).resolve()
sites=json.loads((folder/"stations.json").read_text(encoding="utf-8-sig"))
hubs=[s for s in sites if s["scale"]=="Regional freight"]
colors=["#47b8b2","#e9ad54","#c489a4","#88ac69","#81aee2","#bf9ed6"]
im=Image.new("RGB",(1800,1330),"#11202a")
draw=ImageDraw.Draw(im)

def font(size):
    for path in ("C:/Windows/Fonts/segoeui.ttf","DejaVuSans.ttf"):
        try:return ImageFont.truetype(path,size)
        except OSError:pass
    return ImageFont.load_default()

def label(x,y,s,size,color="#dfebe9"):
    draw.text((x,y),s,font=font(size),fill=color)

def project(lat,lon):
    return (90+(lon+180)/360*1620,150+(90-lat)/180*630)

def marker(x,y,s,c,z):
    if s["scale"]=="Regional freight":
        draw.polygon([(x,y-z*1.5),(x+z*1.5,y),(x,y+z*1.5),(x-z*1.5,y)],fill=c,outline="#ffffff",width=2)
    elif s["scale"]=="Medium mine":
        draw.rectangle((x-z,y-z,x+z,y+z),fill=c,outline="#14212a")
    else:draw.ellipse((x-z,y-z,x+z,y+z),fill=c,outline="#14212a")

label(68,35,"MERIDIAN   /   SURFACE FREIGHT",44)
label(70,95,f"{len(sites)} stations   •   Geographic coordinates   /   regional insets in kilometres",23,"#9ab2bf")
for lon in range(-180,181,30):
    x,y=project(0,lon)
    draw.line((x,150,x,780),fill="#344651")
    label(x-21,785,str(lon)+"°",17)
for lat in range(-90,91,30):
    x,y=project(lat,0)
    draw.line((90,y,1710,y),fill="#50616a" if lat==0 else "#344651")
    label(30,y-11,str(lat)+"°",17)
regions={h["id"]:i for i,h in enumerate(hubs)}
for s in sorted(sites,key=lambda v:v["scale"]=="Regional freight"):
    x,y=project(s["lat"],s["lon"])
    marker(x,y,s,colors[regions[s["hub"]]%6],6 if s["scale"]=="Regional freight" else 4)
    if s["scale"]=="Regional freight":label(x+12,min(752,max(152,y-27)),s["id"],20)
for j,h in enumerate(hubs):
    if j>=6:break
    group=[s for s in sites if s["hub"]==h["id"]]
    x0,y0=70+285*j,896
    draw.rounded_rectangle((x0,y0,x0+258,y0+301),radius=8,outline="#47606b",fill="#192c36")
    label(x0+14,y0+9,h["id"]+"  "+h["name"].split()[0],23,colors[j])
    scale=max(60,max(s["to_hub_km"] for s in group))/100.
    cx,cy=x0+129,y0+159
    for s in group:
        # Azimuthal equidistant around the hub gives undistorted dispatch distances.
        a,b=map(math.radians,(h["lat"],s["lat"]))
        dl=math.radians(s["lon"]-h["lon"])
        az=math.atan2(math.sin(dl)*math.cos(b),math.cos(a)*math.sin(b)-math.sin(a)*math.cos(b)*math.cos(dl))
        d=s["to_hub_km"]/scale
        x,y=cx+d*math.sin(az),cy-d*math.cos(az)
        draw.line((cx,cy,x,y),fill="#40525b")
        marker(x,y,s,colors[j],4)
    marker(cx,cy,h,colors[j],4)
    bars=[m*10**e for e in range(-1,5) for m in (1,2,5)]
    length=min(bars,key=lambda km:abs(km/scale-56.))
    bar=length/scale
    draw.line((x0+15,y0+274,x0+15+bar,y0+274),fill="#e3ecec",width=2)
    label(x0+15+bar+6,y0+260,f"{length:g} km",17)
label(72,830,"REGIONAL DISTRICTS",29)
for i,k in enumerate(("Regional freight","Medium mine","Small mine")):
    marker(95+i*285,1255,{"scale":k},"#d2ddd7",7)
    label(116+i*285,1238,k,23)
label(1060,1238,"Mean radius 1,500 km   •   north up",23,"#afc1c7")
im.save(folder/"global-atlas.png",optimize=True)

near=[s["nearest_km"] for s in sites]
q1,_,q3=quantiles(near,n=4,method="inclusive") if len(near)>1 else [near[0]]*3
outliers=[s["id"] for s in sites if s["nearest_km"]>q3+1.5*(q3-q1)]
keys=["id","name","scale","hub","district","commodity","basis","lat","lon","heading","area_km2","nearest_km","to_hub_km","max_grade_deg","pad_grade_deg","approach_margin_m"]
headings=["站号","名称","规模","货运站","矿区","采集物","选址依据","纬度 °","经度 °","朝向 °","占地 km²","最近邻 km","至货运站 km","最大地形坡度 °","泊位地形坡度 °","进近余量 m"]
def table(headers,rows):
    return "<table><thead><tr>"+"".join("<th>"+html.escape(str(h))+"</th>" for h in headers)+"</tr></thead><tbody>"+"".join("<tr>"+"".join("<td>"+html.escape(str(v))+"</td>" for v in row)+"</tr>" for row in rows)+"</tbody></table>"
summary=[]
for h in hubs:
    group=[s for s in sites if s["hub"]==h["id"] and s!=h]
    c=Counter(s["scale"] for s in group)
    dist=[s["to_hub_km"] for s in group]
    summary.append([h["id"],c["Small mine"],c["Medium mine"],
                    f'{min(s["nearest_km"] for s in group):.2f}' if group else "—",
                    f"{min(dist):.2f} – {max(dist):.2f}" if dist else "—",
                    f"{median(dist):.2f}" if dist else "—"])
page='''<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Meridian 地表货运目录</title>
<style>body{font:15px system-ui,sans-serif;margin:35px;color:#1b3036;background:#f4f7f6}img{width:min(100%,1100px)}table{border-collapse:collapse;background:white}td,th{padding:7px 10px;border:1px solid #c9d4d4;text-align:left;white-space:nowrap}th{background:#213e48;color:white;position:sticky;top:0}input{padding:9px;width:24em}section{overflow:auto;max-height:65vh;margin-top:14px}</style>
<h1>Meridian 地表货运目录</h1><img src="global-atlas.png" alt="全球与各服务区分布图"><h2>区域航程</h2>'''
page+=table(["货运站","小型","中型","矿站最近邻最小值 km","矿站至货运站范围 km","航程中位数 km"],summary)
crowded=[s["id"] for s in sites if s["nearest_km"]<q1-1.5*(q3-q1)]
page+=f"<p>球面最近邻中位数为 {median(near):.2f} 公里，范围为 {min(near):.2f} 至 {max(near):.2f} 公里。按四分位距的 1.5 倍筛查，偏远站点为 {', '.join(outliers) or '无'}，过密站点为 {', '.join(crowded) or '无'}。</p>"
page+="<h2>站点清单</h2><input id=q placeholder='按站号、矿区、名称或矿种筛选'><section id=sites>"+table(headings,([s[k] for k in keys] for s in sites))+"</section>"
page+="<script>q.oninput=()=>{for(const r of document.querySelectorAll('#sites tbody tr'))r.hidden=!r.textContent.toLowerCase().includes(q.value.toLowerCase())}</script></html>"
(folder/"station-directory.html").write_text(page,encoding="utf-8")
print("Regions:",summary,"nearest km:",min(near),median(near),max(near),"isolated:",outliers)
