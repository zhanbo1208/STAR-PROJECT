"""Bake the freight kit's shared, padded 4 x 4 PBR trim sheet (Pillow and NumPy)."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parents[1] / "ArtSource/Freight"
CELL, PAD = 512, 8
N = CELL - 2 * PAD
# Order is shared with the mesh authoring script. RGB is display-referred paint.
FINISHES = [
    ("Shell", (71, 68, 61), .76, .22), ("Clay", (146, 76, 51), .71, .18),
    ("Bone", (170, 167, 152), .68, .25), ("Frame", (52, 50, 47), .65, .48),
    ("Tread", (105, 102, 93), .54, .57), ("Grille", (61, 65, 64), .67, .41),
    ("Glass", (70, 100, 109), .21, .65), ("Stripe", (202, 152, 61), .61, .28),
    ("Refinery", (44, 47, 47), .54, .20), ("Security", (44, 47, 47), .54, .20),
    ("MineID", (148, 77, 46), .64, .22), ("Lamp", (235, 222, 187), .30, .08),
    ("Deck", (44, 49, 48), .82, .18), ("Handling", (75, 83, 84), .72, .33),
    ("Pipe", (106, 109, 104), .46, .72), ("Liner", (57, 59, 56), .87, .04),
]


def font(size):
    for family in ("bahnschrift.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(family, size)
        except OSError:
            pass
    return ImageFont.load_default(size=size)


def label(index):
    # Draw on a wide sign then store in a square cell; the mesh restores its aspect.
    im = Image.new("RGBA", (1000, 300))
    d = ImageDraw.Draw(im)
    if index in (8, 9):
        d.rounded_rectangle((20, 37, 202, 263), 5, fill="#e0ad49")
        d.text((35, 43), "GATE", font=font(33), fill="#323330")
        d.text((72, 81), "2", font=font(125), fill="#282a29")
        d.text((234, 54), "REFINERY" if index == 8 else "SECURITY", font=font(94), fill="#ece9d9")
        d.text((239, 178), "ORE RECEIVING" if index == 8 else "ACCESS CONTROL", font=font(35), fill="#d6b979")
        if index==8:
            d.line([(941,140),(839,140),(878,98)],fill="#e8deb7",width=16)
            d.line([(839,140),(878,182)],fill="#e8deb7",width=16)
        else:
            d.line([(897,84),(897,188),(852,146)],fill="#e8deb7",width=16)
            d.line([(897,188),(942,146)],fill="#e8deb7",width=16)
        d.ellipse((498,254,518,274),fill="#9fcb8a")
        d.ellipse((547,254,567,274),fill="#d88059")
    else:
        d.text((28, 14), "FIELD OPS", font=font(123), fill="#e2dbbf")
        d.text((35, 190), "SURFACE OPERATIONS", font=font(48), fill="#e5d9bd")
        for j in range(11):
            d.rectangle((775+j*15, 72, 779+j*15, 170-(j%3)*16), fill="#e6c9a5")
    return im.resize((N, N), Image.Resampling.LANCZOS)


def bake(index, name, rgb, rough, metal):
    rng = np.random.default_rng(84127 + index)
    y, x = np.mgrid[:N, :N]
    def noise(nx, ny):
        grid = Image.fromarray(rng.integers(0, 256, (ny, nx), dtype=np.uint8))
        return np.asarray(grid.resize((N, N), Image.Resampling.BICUBIC)).astype(float)/127.5-1
    grain, streak, cloud = noise(N, N), noise(170, 4), noise(12, 12)
    height = .24*grain + .8*streak
    if name in ("Shell","Frame","Handling","Clay"):
        height=.18*grain+.33*streak
    edge = np.minimum.reduce([x, y, N-1-x, N-1-y])
    seam = (edge < 4) | ((edge >= 8) & (edge < 10))
    dirt = np.clip((13-edge)/13, 0, 1)
    wear = (edge < 2.5 + 4.3*streak + 1.8*grain) & (cloud > -.5)
    tone = 5*grain + 4*streak + 7*cloud - 13*dirt - 19*seam
    height -= 3.3*seam
    if name in ("Frame", "Clay", "Shell", "Handling", "Deck", "Bone"):
        for xx in (18, N-19):
            for yy in (18, N-19):
                r = np.hypot(x-xx, y-yy)
                tone += 18*(r<5) - 23*((r>5)&(r<8)) - 30*((r<3)&(abs(y-yy)<1.4))
                height += 2*(r<5)
    if name in ("Clay","Shell","Handling"):
        # Stamped service lids, a reveal and a thin chalked edge. Dust settles
        # below the door, fasteners and the lip rather than across whole panels.
        ox,oy=(.49,.54) if name=="Clay" else (.52,.51)
        perimeter=np.maximum(np.abs(x-N*ox)-N*.34,np.abs(y-N*oy)-N*.29)
        reveal=np.abs(perimeter)<2
        shoulder=np.abs(perimeter-4.3)<1.2
        tone-=15*reveal
        tone+=7*shoulder
        height+=1.75*shoulder-2.8*reveal
        for u in (.17,.82):
            runoff=np.exp(-((x-u*N)/3.8)**2)*np.exp(-np.maximum(0,y-.25*N)/58)*(y>.25*N)
            tone-=8*runoff
        if name=="Clay":
            pigment=3*cloud+3*noise(6,14)
            tone+=pigment-8*np.exp(-((y-N*.79)/11)**2)
    if name == "Deck":
        hatch=np.maximum(np.abs(x-N*.51)-N*.28,np.abs(y-N*.48)-N*.32)
        tone-=14*(np.abs(hatch)<2.3)
        height-=1.8*(np.abs(hatch)<2.3)
    if name == "Tread":
        a, b = (x+y)%43, (x-y)%43
        diamond = ((a<4)&(b<22)) | ((b<4)&(a>=22))
        tone += 22*diamond
        height += 3.5*diamond
    if name == "Grille":
        holes = ((x%21<12)&(y%17<9))
        tone -= 34*holes
        height -= 3*holes
    if name == "Stripe":
        tone -= 96*((x+y)%150<68)
    if name == "Glass":
        tone += 16*np.exp(-((y-.21*N+.13*x)/38)**2)
    if name in ("Deck","Liner"):
        # Tire scrub and a polished transfer path stay on traffic panels.
        tracks = np.maximum(np.exp(-((x-115+.08*y)/22)**2), np.exp(-((x-335+.08*y)/21)**2))
        tone -= (13 if name=="Liner" else 19)*tracks*(.72+.28*cloud)
        if name=="Liner":
            # Fine mineral aggregate on the paved approach and dense rubber at
            # pod seals. Low contrast keeps long-distance mips neutral.
            tone=2.4*grain+2.5*cloud+.25*tone
            height=.28*grain+.12*height
    if name in ("Clay","Bone","Frame","Handling","Deck","Tread"):
        for _ in range(42 if name in ("Tread","Deck") else 13):
            xx, yy = rng.integers(0,N,2)
            length = rng.integers(10,86)
            scar = (abs(y-yy-(x-xx)*.21)<rng.uniform(.48,1.4)) & (x>xx) & (x<xx+length)
            wear |= scar & (grain>-.5)
    color = np.clip(np.array(rgb)[None,None,:]+tone[:,:,None],0,255)
    dust=np.zeros_like(height)
    if name in ("Clay","Shell","Handling","Frame"):
        # Chalky, sun-faded upper paint and ochre dust below folded seams.
        dust=np.clip(.34+.38*noise(7,18)+.21*streak,0,1)*np.exp(-((y-N*.84)/(.18*N))**2)
        chalk=np.clip(.18+.26*cloud+.13*streak,0,.43)*(1-y/N)
        color+=(np.array([153,136,116])-color)*chalk[:,:,None]*.52
        color+=(np.array([128,102,75])-color)*dust[:,:,None]*.48
    if name in ("Tread","Deck","Liner"):
        # Windblown mineral fines collect along joints; rubber and slid cargo
        # cut clean paths through the deposit at the principal wheel tracks.
        dust=np.clip(.66+noise(6,9)*.72,0,1)*np.exp(-edge/(N*.081))
        if name!="Tread":dust*=1-.75*tracks
        deposit=.25 if name=="Liner" else .37 if name=="Deck" else .58
        color+=(np.array([137,117,86])-color)*dust[:,:,None]*deposit
        if name=="Liner":
            color+=((grain>.66)*9-(grain<-.67)*6)[:,:,None]
    steel = np.clip(np.array([144,139,124])+tone[wear,None]*.45,0,255)
    exposure = .34 if name in ("Deck","Liner") else .72 if name=="Tread" else .88
    color[wear] = color[wear]*(1-exposure)+steel*exposure
    if name in ("Refinery","Security","MineID"):
        graphic = np.asarray(label(index)).astype(float)
        a = graphic[:,:,3:4]/255
        color = color*(1-a) + (graphic[:,:,:3]+tone[:,:,None]*.45)*a
    emissive = np.zeros_like(height)
    if name in ("Refinery","Security"):
        emissive = .51 * graphic[:,:,3]/255
    elif name == "Lamp":
        emissive = .88 + .09*np.cos(x*.16)
    dy, dx = np.gradient(height)
    normal = np.stack([-dx*.11, -dy*.11, np.ones_like(dx)], axis=-1)
    normal /= np.linalg.norm(normal,axis=-1,keepdims=True)
    ao = np.clip(.98-.21*seam-.06*dirt,0,1)
    packed = np.stack([ao, np.clip(rough+.05*cloud+.12*dust-.23*wear,0,1),
                       np.clip(metal+.51*wear-.14*dust,0,1), emissive], axis=-1)
    return [color, (normal*.5+.5)*255, packed*255]


def main():
    OUT.mkdir(exist_ok=True,parents=True)
    sheets = [Image.new(mode,(CELL*4,CELL*4)) for mode in ("RGB","RGB","RGBA")]
    for i, args in enumerate(FINISHES):
        for sheet, tile in zip(sheets,bake(i,*args)):
            # Contrast around pale stencilling can overshoot display white.
            # Saturate before quantization so a bright letter cannot wrap to black.
            pixels = np.clip(tile,0,255).astype(np.uint8)
            padded = np.pad(pixels,((PAD,PAD),(PAD,PAD),(0,0)),mode="edge")
            sheet.paste(Image.fromarray(padded),((i%4)*CELL,(i//4)*CELL))
    for name, sheet in zip(("Color","Normal","Masks"),sheets):
        sheet.save(OUT/f"T_Freight_{name}.png",optimize=True)
    # A repeatable, wrapping 2.8 m material-detail map. The large trim cells
    # carry assembly wear; this layer retains grit at walking distance.
    rng=np.random.default_rng(9247)
    a=rng.normal(0,1,(512,512))
    small=(a+np.roll(a,1,0)+np.roll(a,1,1)) / 3
    buff=sum(np.roll(small,i,0) for i in range(-9,10))/19
    grain=np.clip(128+25*small+49*buff+8*a,0,255).astype(np.uint8)
    Image.fromarray(grain).save(OUT/"T_Freight_Detail.png",optimize=True)


if __name__ == "__main__":
    main()
