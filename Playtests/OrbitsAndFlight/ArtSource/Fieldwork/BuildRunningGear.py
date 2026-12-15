"""Meridian running gear. Journal datum 430 mm, steel running radius 427 mm."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *

begin('RunningGear')
cream,red,iron,brass,rubber,steel='EnamelCream','TransitTeal','TractionIron','DoorBrass','WindowGasket','AxlePolish'
for name in palettes['Transit/Finishes']:
    slots[name]='/Game/Survey/Workshop/Profiles/MeridianExpress/MI_MeridianExpress_'+name
tints[red]=(.436,.052,.024)
part('ExpressAxle')
# A complete wheelset rotates on the Y axis. Keep the polished rolling bands
# centred at ±1.335 m on the two rails. No collision or gameplay constraints.
turned('Stepped shaft',(0,0,0),(0,1,0),[(-1.24,.108),(-1.19,.11),(-1.09,.11),
    (-1.03,.087),(.92,.087),(1.05,.119),(1.24,.118)],iron,32)
for side in (-1.,1.):
    def lathe(label,prof,mat,n=40):
        if label in ('Rolled tyre','Return plate','Ground braking ring'):
            # Revolve a *closed* annular section. Keep the darker centre and
            # bearing recess visible on the forward face.
            vertices=[(r*cos(tau*j/n),side*y,r*sin(tau*j/n)) for y,r in prof for j in range(n)]
            faces=[]
            for i in range(len(prof)):
                a=i*n;b=((i+1)%len(prof))*n
                for j in range(n):
                    q=(j+1)%n
                    faces.append((a+j,a+q,b+q,b+j))
            return shop.object_from_faces(label,vertices,faces,mat)
        return turned(label,(0.,0.,0.),(0.,side,0.),prof,mat,n)
    lathe('Forged centre',[(1.172,.155),(1.206,.183),(1.224,.253),(1.235,.37),(1.261,.406),
                            (1.385,.41),(1.396,.398),(1.397,.351),(1.370,.292),(1.384,.21),(1.395,.184)],iron,64)
    lathe('Rolled tyre',[(1.253,.389),(1.263,.417),(1.286,.427),(1.384,.427),(1.398,.418),(1.407,.397),
                         (1.408,.367),(1.399,.354),(1.262,.354)],steel,96)
    lathe('Return plate',[(1.399,.342),(1.414,.365),(1.42,.35),(1.407,.316),(1.404,.244),(1.429,.196),(1.394,.187),(1.371,.298)],iron,64)
    lathe('Journal rim',[(1.415,.189),(1.426,.202),(1.447,.201),(1.455,.182)],red,48)
    lathe('Outboard boss',[(1.446,.167),(1.461,.169),(1.468,.143),(1.504,.136),(1.517,.118)],iron)
    lathe('Oil seal',[(1.51,.124),(1.517,.127),(1.528,.125),(1.531,.116)],rubber)
    lathe('Cover',[(1.519,.10),(1.534,.108),(1.558,.083),(1.562,.076)],steel,20)
    lathe('Fill plug',[(1.56,.042),(1.573,.043)],brass,6)
    # The tire witness mark crosses the retaining plate. Six shallow recesses
    # pick up the travelling highlight without doubling the sidewall thickness.
    for k in range(6):
        angle=tau*k/6.
        c,s=cos(angle),sin(angle)
        pin('Face bolt',(c*.151,side*1.446,s*.151),(c*.151,side*1.47,s*.151),.017,steel,6,.002)
        angle+=pi/6.
        c,s=cos(angle),sin(angle)
        pin('Pilot recess',(c*.265,side*1.401,s*.265),(c*.265,side*1.409,s*.265),.043,rubber,16)
    box('Witness mark',(.00,side*1.422,-.345),(.026,.008,.049),cream,.003)
    lathe('Brake spider',[(.862,.173),(.884,.245),(.928,.249),(.934,.192)],iron)
    lathe('Ground braking ring',[(.887,.249),(.892,.277),(.922,.277),(.927,.249)],steel,48)
close()

part('ExpressBolster')
# Centre between the two axles. The steering bolster and both sprung primary
# links stay in the track frame. A rocking bearing supports the tilting cabin.
box('Tubular crossmember',(0.,0.,.486),(.468,2.56,.26),iron,.037)
turned('Roll thrust bearing',(0.,0.,.601),(0.,0.,1.),[(0.,.354),(.037,.39),(.086,.39),
        (.092,.346),(.151,.276),(.192,.262)],steel,32)
for k in range(4):
    z=.759+k*.026
    pin('Bellows',(0.,0.,z),(0.,0.,z+.029),.313 if k%2 else .324,rubber,28,.004)
for s in (-1.,1.):
    box('Forged radius arm',(0.,s*1.064,.577),(2.56,.135,.186),iron,.027)
    box('Inspection cover',(0.,s*1.46,.612),(.636,.087,.152),red,.024)
    for end in (-1.,1.):
        x=end*.235
        box('Piston seat',(x,s*1.318,.35),(.198,.397,.073),iron,.013)
        box('Spring stop',(x,s*1.328,.711),(.277,.354,.063),steel,.011)
        pin('Lower sleeve',(x,s*1.422,.341),(x,s*1.422,.56),.066,iron,16,.008)
        pin('Mirror plunger',(x,s*1.422,.56),(x,s*1.422,.696),.047,steel,16,.002)
        path=[]
        for j in range(65):
            a=tau*j/16.
            path.append((x+.102*cos(a),s*1.418+.102*sin(a),.392+j*.00448))
        rail('Progressive coil',path,.016,steel,8)
        pin('Lug',(x,s*1.441,.388),(x,s*1.505,.388),.051,rubber,16)
        pin('Nut',(x,s*1.504,.388),(x,s*1.522,.388),.033,brass,6)
        beam('Spring yoke',(x,s*1.345,.381),(end*.721,s*1.107,.56),.073,.056,iron,.01)
        box('Brake saddle',(end*.92,s*.881,.716),(.369,.213,.127),iron,.022)
        beam('Reaction link',(end*.965,s*.875,.745),(end*.282,s*.629,.571),.075,.056,steel,.008)
close()
finish()
