"""Shaped seat covers in the existing slide and pilot frame, Blender metres."""
from math import cos,sin,pi,exp
from mathutils import Vector

CLOTH='M_Seat_Fabric'
HEM='M_Cabin_Quilting'
KEY='M_Metal_Bare'
CAST='M_Cockpit_FrameMatte'
WEB='M_Shoe_Rubber'
WAX='M_Deck_Burnished'

def build(k,parts,steel):
    def welt(name,chain,r=.0026,mat=HEM,axis=(0,0,1)):
        # Sweep once to carry the piping through turns without end discs.
        rings=[]
        for i,p in enumerate(map(Vector,chain)):
            d=(Vector(chain[min(i+1,len(chain)-1)])-Vector(chain[max(0,i-1)])).normalized()
            a=d.cross(Vector(axis)).normalized()
            b=d.cross(a).normalized()
            rings.append([p+(a*sin(pi*j*.25)+b*cos(pi*j*.25))*r for j in range(8)])
        parts.append(k.loft(name,rings,[mat],smooth=57))

    # Rear and forward rolls turn down over the pan. The foam crown is
    # supported under the thighs and pressed just below the two seat bones.
    ribs=[]
    stations=[(3.675,.213,.572,.633),(3.679,.241,.559,.656),(3.691,.258,.545,.672),
              (3.710,.267,.540,.68),(3.72,.271,.540,.68)]
    stations.extend((3.74+.02*i,.275-.007*max(0.,(i-14.)/6.)**1.3,.54,.68) for i in range(21))
    stations.extend([(4.155,.261,.542,.675),(4.169,.253,.548,.668),(4.182,.240,.557,.650),
                     (4.185,.218,.572,.631)])
    for x,w,b,h in stations:
        line=[]
        t=max(0.,min(1.,(x-3.685)/.12,(4.183-x)/.091))
        for j in range(41):
            q=(j-20)/20
            a=abs(q)
            hip=exp(-((x-3.961)/.098)**2-((a-.36)/.219)**2)
            lift=exp(-((a-.829)/.155)**2)
            bind=exp(-((a-.65)/.052)**2)
            ripple=.0015*sin(q*16.+x*13.)*sin(q*5.-x*22.)+.001*cos(x*138.+a*19.)*lift
            z=h+t*(.033*lift-.008*hip-.006*bind+ripple)-.032*a**15
            line.append((x,q*w,z))
        line.extend([(x,w,b+.030),(x,.985*w,b+.014),(x,.942*w,b+.003),(x,.83*w,b),
              (x,-.83*w,b),(x,-.942*w,b+.003),(x,-.985*w,b+.014),(x,-w,b+.030)])
        ribs.append(line)
    parts.append(k.loft("Seat pan",ribs,[CLOTH,WEB],lambda i,j:1 if 43<=j<=45 else 0,smooth=62))
    for j in (7,33):welt("Compressed pan seam",[r[j] for r in ribs],.0022,WEB)
    for j in (40,0):
        welt("Rolled cushion piping",[r[j] for r in ribs])
    for d in (-1,1):
        # Metal cheek follows the hard base. The two recessed pins pick
        # up the crossed tracks and are clear of the standing envelope.
        y=d*.269
        parts.append(k.box("Suspension pan",(3.922,y,.561),(.407,.019,.045),CAST,.008))
        for x in (3.775,4.081):
            parts.append(k.tube("Slide end button",(x,y,.563),(x,y+d*.015,.563),.015,WAX,sides=18))
            parts.append(k.tube("Inboard track pin",(x,y+d*.013,.563),(x,y+d*.020,.563),.007,KEY,sides=6))
        rows=[]
        for z,advance,width,tilt in ((.706,.013,.019,-.012),(.726,.038,.035,-.010),(.785,.057,.042,-.006),
                (.83,.058,.043,0.),(.893,.049,.041,0.),(1.02,.037,.041,.003),(1.094,.057,.04,.0),
                (1.141,.046,.031,-.009),(1.166,.012,.023,-.019)):
            centre=.244+tilt
            rows.append([(3.847+(.035+advance)*a,d*(centre+b*width),z) for a,b in
                    ((-.76,-.61),(.01,-1.),(.66,-.93),(.95,-.65),(1.,-.18),(.93,.51),(.61,.89),(.17,1.),
                    (-.61,.92),(-.89,.59),(-.90,-.31))])
        parts.append(k.loft("Seat side bolster",rows,[CLOTH],smooth=56))
        welt("Bolster welting",[r[6] for r in rows],axis=(1,0,0))
        parts.append(k.tube("Seat shoulder web keeper",(3.783,d*.155,1.19),(3.834,d*.155,1.19),.032,steel,sides=24))

    # Five individual transverse cushions. The deep joint on the lower
    # cushion clears the lap restraint and continues into the piping.
    for j,(z,half,depth,h) in enumerate(((.745,.176,.044,.035),(.821,.179,.047,.037),
            (.896,.186,.039,.034),(.978,.180,.033,.041),(1.071,.183,.031,.047))):
        rolls=[]
        for i in range(-13,14):
            q=i/13.
            x=3.878+depth*(.76+.24*q*q-.37*(abs(q)**10)+.027*cos(q*13.+j*.6))
            u=h*(1.-.19*abs(q)**8)
            at=z+.008*q*q
            rolls.append([(3.865+f*(x-3.865),half*q,at+a*u) for f,a in ((0.,-.79),(.43,-1.),(.786,-.88),
                   (.933,-.6),(1.,.04),(.925,.58),(.71,.905),(.443,1.),(0.,.82))])
        parts.append(k.loft("Seat-back cushion rib",rolls,[CLOTH],smooth=58))
        if j in (1,4):welt("Bound lumbar edge",[r[6] for r in rolls],.00195)
