"""Bake the center's weathered alloy, service decks, wayfinding paint and light lenses."""
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw

OUT=Path(__file__).resolve().parents[1]/"ArtSource/LogisticsCenter"
N,P=488,12
# Display RGB, microfacet roughness, exposed metallic fraction.
PALETTE=[
 ("Armor",(76,79,73),.76,.33),("Rib",(54,58,55),.72,.37),("Edge",(102,106,96),.66,.47),("Recess",(39,43,41),.84,.18),
 ("Deck",(84,83,75),.79,.26),("Runway",(91,93,91),.76,.24),("Vents",(58,61,59),.70,.46),("Pipe",(137,121,89),.60,.53),
 ("Insignia",(79,79,69),.72,.31),("Caution",(175,130,52),.67,.23),("Conduit",(104,101,86),.57,.52),("Seal",(48,47,42),.88,.09),
 ("Amber",(242,157,48),.46,.09),("Worklight",(228,222,196),.43,.07),("Ice",(133,185,196),.43,.11),("Machinery",(112,108,90),.73,.36)]


def tile(index,name,rgb,rough,metal):
    rng=np.random.default_rng(12977+index)
    def noise(w,h):
        im=Image.fromarray(rng.integers(0,256,(h,w),dtype=np.uint8))
        return np.asarray(im.resize((N,N),Image.Resampling.BICUBIC)).astype(float)/127.5-1.
    y,x=np.mgrid[:N,:N]
    grain,cloud,drip=noise(N,N),noise(13,13),noise(90,5)
    e=np.minimum.reduce((x,y,N-1-x,N-1-y))
    tone=2.6*grain+4.3*cloud+2.1*drip
    height=.24*grain+.32*drip
    seam=(e<4)|((e>8)&(e<11))
    exposure=(e<2+2.2*drip+2.*grain)&(cloud>-.4)
    ao=np.ones_like(height)*.97
    if name not in ("Amber","Worklight","Ice"):
        tone-=19*seam
        height-=3*seam
        ao-=.23*seam
    if name in ("Machinery",):
        for xx in (19,N-20):
            for yy in (18,N-19):
                d=np.hypot(x-xx,y-yy)
                tone+=15*(d<4)-18*((d>4)&(d<7))
                tone-=5*np.exp(-((x-xx)/3.5)**2)*np.exp(-np.maximum(0,y-yy)/46)*(y>yy)
                height+=2*(d<4)
    if name in ("Armor","Rib","Deck","Machinery","Runway"):
        # Rolled plate courses, expansion joints and cap fasteners at the facade scale.
        split=(np.abs(x-244)<2.2)|((np.abs(y-275)<2.1)&(x<244))
        shoulder=(np.abs(x-248)<1.6)|((np.abs(y-279)<1.5)&(x<244))
        tone+=7*(x>246)-3*((y>276)&(x<244))-22*split+7*shoulder
        height-=2.6*split
        ao-=.11*split

    if name=="Vents":
        grille=((x%26)<18)&((y%20)<9)
        tone-=30*grille
        height-=4*grille
    if name=="Runway":
        tracks=np.exp(-((x-127)/25)**2)+np.exp(-((x-345)/24)**2)
        tone-=14*tracks*(.83+.17*cloud)
    if name=="Caution":
        tone-=79*((x+y)%128<58)
    for _ in range(19 if name in ("Deck","Runway","Edge") else 7):
        xx,yy=rng.integers(0,N,2)
        scratch=(abs(y-yy-(x-xx)*.16)<rng.uniform(.45,1.2))&(x>xx)&(x<xx+rng.integers(9,57))
        exposure|=scratch&(grain>-.3)
    col=np.clip(np.asarray(rgb)+tone[:,:,None],0,255)
    col[exposure]=col[exposure]*.45+np.array([159,147,120])*.55
    glow=np.zeros_like(height)
    if name=="Insignia":
        stamp=Image.new("L",(N,N));d=ImageDraw.Draw(stamp)
        def hexagon(radius):
            return [(N/2+radius*np.cos(i*np.pi/3),N/2+radius*np.sin(i*np.pi/3)) for i in range(6)]
        d.polygon(hexagon(193),fill=226);d.polygon(hexagon(156),fill=83)
        d.polygon(hexagon(126),fill=206);d.line([(245,119),(245,241),(147,300)],fill=97,width=10)
        d.line([(245,241),(345,301)],fill=97,width=10)
        a=np.asarray(stamp)/255*(1-.28*exposure)
        col=col*(1-a[:,:,None])+(np.array([183,136,48])+tone[:,:,None]) *a[:,:,None]
        glow=.043*a
    if name in ("Amber","Worklight","Ice"):
        glow=(.92-.25*((x%36)<4))*(1-.5*seam)
        col*= (1-.14*((x%36)<4))[:,:,None]
    dy,dx=np.gradient(height)
    normal=np.stack((-dx*.13,-dy*.13,np.ones_like(dx)),axis=-1)
    normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
    orm=np.stack([ao,np.clip(rough+.045*cloud-.095*exposure,0,1),np.clip(metal+.24*exposure,0,1),glow],axis=-1)
    return col,(normal*.5+.5)*255,orm*255


if __name__=="__main__":
    OUT.mkdir(parents=True,exist_ok=True)
    sheets=[Image.new(m,(2048,2048)) for m in ("RGB","RGB","RGBA")]
    for i,entry in enumerate(PALETTE):
        for sheet,data in zip(sheets,tile(i,*entry)):
            padded=np.pad(data,((P,P),(P,P),(0,0)),mode="edge").astype(np.uint8)
            sheet.paste(Image.fromarray(padded),(i%4*512,i//4*512))
    for sheet,name in zip(sheets,("Color","Normal","Masks")):
        sheet.save(OUT/f"T_Center_{name}.png",optimize=True)
    # Periodic brushed grain at a fixed texel density on the larger bulkheads.
    rng=np.random.default_rng(715)
    y,x=np.mgrid[:512,:512]
    d=133+8*rng.normal(size=(512,512))+8*np.sin(2*np.pi*(x*3+y)/512)+5*np.cos(2*np.pi*(x*34+y*2)/512)
    # Repeating 3.2 m sheet-metal course: centimetre-sized screws and gasket.
    joint=(x<2)|((y<2)&(x<262))|((abs(y-256)<2)&(x>=262))
    edge=(x==3)|((y==3)&(x<262))|((y==259)&(x>=262))
    d-=72*joint;d+=30*edge
    for xx,yy in ((12,12),(12,249),(251,12),(276,268),(501,268),(501,499)):
        r=(x-xx)**2+(y-yy)**2
        d-=48*(r<13);d+=27*(r<6);d-=21*((r<5)&(abs(x-xx)<1))
    for _ in range(27):
        xx,yy=rng.integers(5,502,2);length=rng.integers(4,29)
        d+=24*((abs(y-yy+.27*(x-xx))<.95)&(x>xx)&(x<xx+length))
    Image.fromarray(np.clip(d,0,255).astype(np.uint8)).save(OUT/"T_Center_Grain.png")
