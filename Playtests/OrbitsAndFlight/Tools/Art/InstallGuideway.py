"""Guideway concrete beds with actual tie pitch and two lines of brake dust."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from FieldworkMaterials import *

start('M_TrackBed')
uv=coordinates(-1802,-317)
lease=interpolator(node(u.MaterialExpressionPerInstanceRandom,-1820,-628),-1572,-614)
metres=custom("return (Q-float2(0.,1.))*1.589999795;",dict(Q=uv),2,-1532,-316)
tile=custom("return P*.439+float2(.5,.21)*Lot;",dict(P=metres,Lot=lease),2,-1291,-542)
prefix='/Game/Survey/Workshop/Finishes/T_Concrete_'
stone=sample(prefix+'Color',tile,T.SAMPLERTYPE_COLOR,-973,-818)
pits=sample(prefix+'Normal',tile,T.SAMPLERTYPE_NORMAL,-916,207)
orm=sample(prefix+'CalibratedORM',tile,T.SAMPLERTYPE_MASKS,-921,564)
layer=custom("""
float grain=clamp((dot(C,float3(.21,.71,.08))-.031)*2.83,-.072,.145);
float w=max(length(ddx(P)),length(ddy(P)));
float fade=1.-smoothstep(.047,.29,w);
float two=abs(abs(P.y)-1.335);
float dirt=exp2(-12.*two*two)*(.59+.168*sin(P.x*1.58)+grain);
float joint=12.5-abs(P.x);
float seam=(1.-smoothstep(.007,.027+w,joint))*fade;
float bolt=smoothstep(.31,.378,abs(frac((P.x+12.1)/.78+.5)-.5));
float seep=(1.-smoothstep(1.54,1.723,abs(P.y)))*fade*bolt;
float leak=exp2(-1.83*joint*joint)*(.14+.53*abs(cos(12.4*P.x)));
float mixdown=saturate(.55*dirt+.64*seam+.21*seep+leak);
float3 base=lerp(float3(.23,.204,.159),float3(.273,.26,.229),Lot);
float3 rubbed=lerp(base,float3(.064,.053,.042),mixdown);
return float4(rubbed*(1.+grain),mixdown);
""",{'P':metres,'Lot':lease,'C':(stone,'RGB')},4,-589,-445)
prop(custom('return V.rgb;',dict(V=layer),3,-248,-482),'BASE_COLOR')
prop(custom('return clamp(.61+.16*R-.131*D.a,.47,.86);',{'R':(orm,'G'),'D':layer},1,-254,-234),'ROUGHNESS')
prop(custom('return normalize(float3(N.xy*.43,N.z));',{'N':(pits,'RGB')},3,-237,64),'NORMAL')
prop(custom('return O*(1.-.194*D.a);',{'O':(orm,'R'),'D':layer},1,-257,427),'AMBIENT_OCCLUSION')
scalar(0.,'METALLIC')
finish()
