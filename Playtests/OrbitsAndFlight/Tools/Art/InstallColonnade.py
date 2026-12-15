"""New paving for the 32 metre public boulevard slabs and their expansion joint seals."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from FieldworkMaterials import *

start('M_PromenadeSlab')
uv=coordinates()
lease=interpolator(node(u.MaterialExpressionPerInstanceRandom,-1460,-171),-1221,-171)
metres=custom("return (UV-float2(0.,1.))*1.589999795;",dict(UV=uv),2,-966,-485)
# Use the real longitudinal slab ends, the dividing kerb, raised walkway and
# cross-walk positions for drainage, discoloration and repairs.
plan=custom("""
float2 at=P+float2(16.,14.52);
float2 size=float2(3.2,2.54);
float2 block=floor(at/size);
float2 local=(frac(at/size)-.5)*size;
float2 edge=size*.5-abs(local);
float px=max(.001,max(length(ddx(P)),length(ddy(P))));
float fine=1.-smoothstep(.045,.36,px);
float grain=frac(sin(dot(block,float2(9.979,17.813))+Seed*66.47)*2551.99);
float joint=(1.-smoothstep(.007,.015+.52*px,min(edge.x,edge.y)))*fine;
float gasket=(1.-smoothstep(.018,.031+.51*px,abs(frac((P.x+16.)/32.+.5)-.5)*32.))*fine;
float channel=min(abs(P.y+13.97),abs(P.y-.15));
float flow=(1.-smoothstep(.058,.138+.44*px,channel))*(1.-smoothstep(.14,.89,px));
float wet=1.-smoothstep(.13,.51+grain*.61,channel);
float variation=(grain-.45)*.15;
float patch=smoothstep(.91,.95,grain);
float drag=exp(-1.46*abs(abs(P.y+3.9+.84*sin(P.x*.127))-.28));
float damp=1.-.17*wet-.074*drag-.082*exp(-.7*length(P-float2(7.75,-8.8)));
return float3(saturate(.76*joint+.91*gasket+.72*flow),damp*(1.+variation)+patch*.28,patch);
""",dict(P=metres,Seed=lease),3,-681,-436)
rolled=custom("return (P+float2(Seed*6.,Seed*4.))*float2(.73,.629);",dict(P=metres,Seed=lease),2,-804,-22)
tile='/Game/Survey/Workshop/Finishes/T_Concrete_'
colour=sample(tile+'Color',rolled,T.SAMPLERTYPE_COLOR,-577,115)
normal=sample(tile+'Normal',rolled,T.SAMPLERTYPE_NORMAL,-577,479)
prop(custom("""
float3 base=lerp(float3(.227,.187,.144),float3(.195,.195,.185),Plan.z);
float aggregate=min(1.32,.79+6.44*dot(Micro,float3(.31,.56,.13)));
return lerp(base*aggregate*Plan.y,float3(.033,.026,.019),Plan.x);
""",dict(Plan=plan,Micro=(colour,'RGB')),3,-188,-473),'BASE_COLOR')
prop(custom("return .721+.126*Plan.x-.099*Plan.z;",dict(Plan=plan),1,-195,-193),'ROUGHNESS')
prop(custom("""
float2 phase=frac((P+float2(16.,14.52))/float2(3.2,2.54)+.5)-.5;
float2 d=phase*float2(3.2,2.54);
float2 bevel=-.23*sign(d)*smoothstep(.005,.012,abs(d))*(1.-smoothstep(.012,.024,abs(d)))*Plan.x;
return normalize(float3(Micro.xy*.79+bevel,max(.7,Micro.z)));
""",dict(Plan=plan,P=metres,Micro=(normal,'RGB')),3,-243,213),'NORMAL')
scalar(0.,'METALLIC')
finish()
from InstallDistrict import terrace
from InstallWorks import streets
terrace()
streets(avenue=True)
streets()
streets(True)
