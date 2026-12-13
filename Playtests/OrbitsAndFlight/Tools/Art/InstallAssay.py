"""Exchange finishes, same DX normals and metric scale as the installed workshop."""
from pathlib import Path
import sys,os
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from FieldworkMaterials import *

selected=os.getenv('FIELDWORK_ONLY','').split(',')
def use(k):
    return not selected[0] or k in selected
def tint(rgb,x=-212,y=-281):
    return node(u.MaterialExpressionConstant3Vector,x,y,constant=u.LinearColor(*rgb,1.))
def simple(name,colour,rough,metal=0.,light=None):
    if not use(name):return
    start('M_'+name)
    prop(tint(colour),'BASE_COLOR')
    scalar(rough,'ROUGHNESS',55)
    scalar(metal,'METALLIC',187)
    if light:prop(tint(light,-216,345),'EMISSIVE_COLOR')
    finish()
def formed(name,colour,rough,metal,strength=.28,scale=.88):
    if not use(name):return
    start('M_'+name)
    uv=coordinates(-1410,-420)
    tile=custom('return Q*'+str(scale)+';',dict(Q=uv),2,-1196,-370)
    path='/Game/Survey/Workshop/Finishes/T_'+('Drawn_' if metal>.5 else 'Paint_')
    grain=sample(path+'Color',tile,T.SAMPLERTYPE_COLOR,-923,-698)
    relief=sample(path+'Normal',tile,T.SAMPLERTYPE_NORMAL,-897,163)
    contrast='clamp((L-.403)*1.37,-.19,.18)' if metal>.5 else 'clamp((L-.0455)*1.9,-.055,.066)'
    tone=custom('float L=dot(Tex,float3(.22,.67,.11));return '+contrast+';',{'Tex':(grain,'RGB')},1,-634,-191)
    prop(custom('return A*(1.+T);',{'A':tint(colour,-655,-658),'T':tone},3,-314,-579),'BASE_COLOR')
    prop(custom('return '+str(rough)+'-T*.32;',dict(T=tone),1,-301,-71),'ROUGHNESS')
    prop(custom('return normalize(float3(B.xy*'+str(strength)+',B.z));',{'B':(relief,'RGB')},3,-292,289),'NORMAL')
    scalar(metal,'METALLIC')
    finish()

def phosphor():
    if not use('Phosphor'):return
    start('M_Phosphor')
    # Front glazing uses the Workshop XZ projection at .48 m. Two different
    # aperture sizes share the same polariser and edge mask.
    uv=coordinates(-1190,-258)
    angle=node(u.MaterialExpressionFresnel,-1185,27,exponent=2.5,base_reflect_fraction=0.)
    pane=custom("""
float2 p=float2(Q.x,1.-Q.y)*.48;
float2 w=p.x>0.?float2(.310,.119):float2(.093,.0475);
float2 a=p.x>0.?float2(.65,1.281):float2(-2.35,1.16);
float2 v=(p-a)/w;
float2 gap=w-abs(p-a);
float shade=smoothstep(.001,.018,min(gap.x,gap.y));
float taper=max(0.,1.-.18*dot(v,v)-.055*v.y);
return float3(.036,.079,.053)*(.21+.79*shade)*taper*(1.-F*.77);
""",dict(Q=uv,F=angle),3,-451,-189)
    prop(pane,'EMISSIVE_COLOR')
    prop(tint((.015,.048,.044),-307,-392),'BASE_COLOR')
    scalar(.194,'ROUGHNESS',130)
    scalar(.0,'METALLIC',248)
    finish()

def worktop():
    if not use('Silicate'):return
    start('M_Silicate')
    uv=coordinates(-1910,-358)
    p=custom('return float2(Q.x,Q.y)*.48;',dict(Q=uv),2,-1693,-243)
    tile=custom('return Q*1.56;',dict(Q=uv),2,-1484,-679)
    grain=sample('/Game/Survey/Workshop/Finishes/T_Concrete_Color',tile,T.SAMPLERTYPE_COLOR,-1136,-696)
    relief=sample('/Game/Survey/Workshop/Finishes/T_Concrete_Normal',tile,T.SAMPLERTYPE_NORMAL,-898,324)
    # Resin-bound granulate. The two polished elbows sit in front of the
    # receiving pad. Fastener and core feet are surrounded by untouched matte.
    field=custom("""
float2 st=float2(P.x,abs(P.y));
float2 lip=st-float2(-.1,1.426);
float reach=exp(-52.*lip.y*lip.y)*exp(-2.1*lip.x*lip.x);
float tray=length((st-float2(-.11,2.002))*float2(.72,1.27));
float turn=smoothstep(.184,.257,tray)*(1.-smoothstep(.265,.371,tray));
float wipe=reach*(.54+.27*cos(14.*st.x))+.56*turn;
float aa=max(1.e-5,.55*(length(ddx(P))+length(ddy(P))));
float2 cell=st*319.;
float2 j=floor(cell);
float3 n=frac(j.xyx*float3(.1073,.11369,.13787));
n+=dot(n,n.yzx+19.19);
float k=frac((n.x+n.y)*n.z);
float2 d=frac(cell)-.5+.23*float2(sin(k*17.),cos(11.*k));
float grain=(smoothstep(.395,.972,k)-.39)*(1.-smoothstep(.064,.309,length(d)));
grain*=1.-smoothstep(.0005,.002,aa);
float g=clamp((dot(G,float3(.292,.586,.122))-.0303)*2.21,-.059,.105);
return float3(g+grain*.63,wipe,saturate(.35-.112*wipe-.69*g-.18*grain));
""",{'P':p,'G':(grain,'RGB')},3,-628,-465)
    prop(custom('return float3(.505,.37,.221)*(1.+D.x-D.y*.054);',dict(D=field),3,-247,-614),'BASE_COLOR')
    prop(custom('return D.z;',dict(D=field),1,-271,-52),'ROUGHNESS')
    prop(custom('return normalize(float3(N.xy*.074,N.z));',{'N':(relief,'RGB')},3,-299,260),'NORMAL')
    scalar(0.,'METALLIC')
    finish()

if __name__=='__main__':
    worktop()
    formed('Petrol',(.032,.118,.126),.396,0.,.11,1.2)
    formed('GlazeCream',(.634,.59,.479),.32,0.,.067,.75)
    formed('LockerSteel',(.413,.443,.45),.391,1.,.71,1.19)
    formed('SatinBrass',(.606,.336,.128),.334,1.,.37,.93)
    formed('Graphite',(.025,.041,.049),.512,0.,.182,.83)
    formed('GalleryWall',(.265,.29,.275),.677,0.,.26,.245)
    simple('Aperture',(.028,.061,.065),.154,0.,(.014,.035,.025))
    phosphor()
    simple('WarmOpal',(.729,.602,.404),.43,0.,(2.03,.975,.343))
    simple('ClottedOre',(.337,.137,.042),.735)
    simple('CoreWax',(.453,.35,.178),.467)
