"""Paired 1080p diagnostic regions. Luma is Rec.709 on encoded RGB, range 0..255."""
from pathlib import Path
import sys,csv
import numpy as np
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[2]/'Build/Fieldwork'
dest=root/'Evidence/Trials/LightReadings.csv'
def region(points):
    if len(points)==4 and isinstance(points[0],int):
        x,y,X,Y=points
        return slice(y,Y),slice(x,X)
    mask=Image.new('1',(1920,1080),0)
    ImageDraw.Draw(mask).polygon(points,fill=1)
    return np.asarray(mask)
wing=[(475,481),(498,481),(560,485),(620,493),(680,499),(740,505),(800,508),(842,506),(859,501),(859,561),(840,570),(800,576),(740,570),(680,563),(620,554),(560,541),(500,524),(475,517)]
zones={
 '01-wing':{'port':wing,'starboard':[(1919-x,y) for x,y in wing],
            'port_cuff':(754,513,843,560),'starboard_cuff':(1077,513,1166,560)},
 '01-below':{'belly':(914,497,1003,613)},
 '03-eye':{'lower hull':(493,474,777,542),'under wing':(1135,407,1290,434)},
 '03-threshold':{'glass':(666,135,1254,824),'floor':(612,866,1280,1008)},
 '03-shop':{'floor':(639,657,1272,761)},
 '03-wheel':{'contact':(784,866,1086,968)},
 '04-latch':{'gasket':(749,82,896,687)},
 '06-seat':{'left MFD':(520,599,773,770),'panel':(320,610,1500,904)},
 '06-sunward':{'left MFD':(520,642,776,836),'panel':(320,663,1500,953)},
 '09-desk':{'clerk':(755,397,868,493),'floor':(630,927,1200,1029),'counter':(683,722,914,829)},
 '15-lock':{'aisle':(705,747,1215,970),'turn':(843,329,1148,576)},
 '15-night':{'aisle':(705,747,1215,970)},
 '15-well':{'aisle':(705,747,1215,970)},
 '15-archive':{'desk':(490,706,1520,890)}}
for shot in ('01-open','01-bay','01-orbit'):
    zones[shot]={'shoulder':[(603,302),(737,285),(903,392),(1090,508),(1485,621),(1711,697),(1655,904),(1272,767),(819,570),(667,444)],
                 'belly':(301,485,474,693)}
def collect(folder,label):
    output=[]
    for p in sorted(folder.glob('*.jpg')):
        name=p.stem[:]
        short=next((s for s in zones if s==name or name.startswith(s+'-')),None)
        if not short:continue
        im=np.asarray(Image.open(p))
        assert im.shape==(1080,1920,3)
        for key,poly in zones[short].items():
            crop=im[region(poly)].reshape(-1,3).astype(np.float32)
            lum=crop[:,0]*.2126+crop[:,1]*.7152+crop[:,2]*.0722
            q=np.percentile(lum,[5,50,95])
            vals=[*crop.mean(0),*q,q[2]-q[0],lum.std(),(crop.max(1)>=253).mean()*100.,(lum<8).mean()*100.]
            output.append([label,name,key,*['%.3f'%i for i in vals]])
    return output
if __name__=='__main__':
    mode=iter(sys.argv[1:])
    rows=list(csv.reader(dest.open('r',encoding='utf-8-sig'))) if dest.exists() else [['trial','view','region','r','g','b','p05','p50','p95','span90','sigma','max253_pct','near_black_pct']]
    for label,folder in zip(mode,mode):
        new=collect(Path(folder),label)
        assert new,(label,folder)
        rows=[r for r in rows if r[0]!=label]+new
    with dest.open('w',encoding='utf-8-sig',newline='') as f:csv.writer(f).writerows(rows)
