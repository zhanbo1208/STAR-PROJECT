"""Meridian dry service apron. UV0 = local east/north metres. Deck data = width, depth, stand ID."""
from pathlib import Path
import os,sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from FieldworkMaterials import *

def deck():
    start('M_BearingCourse')
    uv=coordinates(-1860,-470)
    site=instance(0,(54.,50.,0.),-1800,-260)
    tile=custom('return P*.405;',dict(P=uv),2,-1246,-657)
    path='/Game/Survey/Workshop/Finishes/T_Concrete_'
    stone=sample(path+'Color',tile,T.SAMPLERTYPE_COLOR,-960,-792)
    bump=sample(path+'Normal',tile,T.SAMPLERTYPE_NORMAL,-940,364)
    # Centreline paint and repairs are registered to equipment coordinates, not the world grid.
    mask=custom("""
struct ServicePaving {
 float cover(float s,float width,float aa)
 {
    return (1.-smoothstep(-aa,aa,s-width))*saturate(1.7*width/aa);
 }
 float stripe(float2 p,float2 e,float aa)
 {
    float2 d=abs(p)-e;
    return (1.-smoothstep(-aa,aa,max(d.x,d.y)))*saturate(2.*min(e.x,e.y)/aa);
 }
 float seed(float2 a) {
    float3 p=frac(a.xyx*float3(.1031,.11369,.13787));
    p+=dot(p,p.yzx+19.19);
    return frac((p.x+p.y)*p.z);
 }
};
ServicePaving s;
float id=round(Site.z);
float2 dim=Site.xy;
float2 border=.5*dim-abs(P);
float edge=min(border.x,border.y);
float aa=max(.0015,.56*max(length(ddx(P)),length(ddy(P))));
float2 slab=(id<-.5)?float2(4.3,4.):((id>2.5)?float2(5.95,4.8125):float2(4.5,5.));
float2 g=(P+dim*.5)/slab;
float2 cell=floor(g);
float seed=s.seed(cell+float2(52,23)*id);
float grit=saturate(6.5*dot(Grain,float3(.38,.48,.14)));
float macro=sin(P.x*.51+P.y*.21)+sin(P.y*.316-P.x*.17)*.76+sin(P.y*1.4+P.x*.9)*.24;
float n=s.seed(floor(P*11.))*saturate(1.-aa*5.);
float2 fold=abs(frac(g+.5)-.5)*slab;
float inset=min(fold.x,fold.y);
float wide=min(abs(frac(g.x*.3333333+.5)-.5)*slab.x*3.,abs(frac(g.y*.5+.5)-.5)*slab.y*2.);
float seam=max(s.cover(inset,.008,aa),s.cover(wide,.015,aa));
float rim=s.cover(inset,.026,aa);
float ivory=0.,ochre=0.,polish=0.,scuff=0.;
float repair=step(.963,seed);
float batch=s.seed(floor((cell+.46)/float2(4.,3.))+id*11.);
float intensity=1.+(seed-.5)*.094+(batch-.5)*.133+.018*macro+.129*repair;
if(id>=0.)
{
    // The original four perimeter bars and stand letter remain flush with the pavement.
    float2 q=abs(P);
    float2 k=dim*float2(.40,.39);
    ivory=max(s.stripe(q-float2(0.,k.y),float2(dim.x*.31,.205),aa),
              s.stripe(q-float2(k.x,0.),float2(.205,dim.y*.30),aa));
    ivory=max(ivory,s.stripe(q-float2(dim.x*.052,0.),float2(.406,dim.y*.105),aa));
    ivory=max(ivory,s.stripe(q,float2(dim.x*.055,.404),aa));
    // End caps and interrupted corner guides.
    float2 outside=abs(q-k+float2(1.,1.));
    ochre=max(s.stripe(outside-float2(0.,1.),float2(1.,.093),aa),
              s.stripe(outside-float2(1.,0.),float2(.093,1.),aa));
    float lane=abs(q.y-(k.y+2.04));
    ochre=max(ochre,s.cover(lane,.060,aa)*step(q.x,dim.x*.305));
    ochre=max(ochre,s.stripe(float2(abs(P.x)-k.x-1.86,frac(P.y*.43)*2.326-1.15),float2(.091,.60),aa)*step(q.y,dim.y*.36));
    float pad=saturate(1.-length((P+float2(1.,1.))/dim)*2.6);
    intensity*=1.-pad*.091;
    if(abs(id)<.5)
    {
        // Trolley centre (14,-9), 0.86 m wheel track, -8 degree bearing. A 6.4 m
        // radius turn joins the service lane at x=21.18. Both arcs share their tangent.
        float2 aim=float2(.99026807,-.13917310);
        float2 side=float2(-aim.y,aim.x);
        float2 aft=P-float2(14.,-9.);
        float2 turn=aft-1.68*aim+6.4*side;
        float run=dot(aft,aim);
        float d=run<1.68 ? dot(aft,side) : length(turn)-6.4;
        if(turn.y<0.)d=turn.x-6.4;
        float pair=abs(abs(d)-.43);
        float sweep=smoothstep(-6.2,-.5,run)*(.73+.13*macro+.14*n);
        scuff+=(.19*s.cover(pair,.067,aa)+.095*s.cover(pair,.155,aa))*sweep;
        polish+=s.cover(pair,.143,aa)*sweep*.79;
        // Service tyres travel east-west behind the lift.
        float bridge=abs(abs(P.y-22.)-.949);
        float track=(1.-smoothstep(-6.,6.,P.x))*(.58+.16*macro);
        scuff+=.30*track*s.cover(bridge,.142,aa);
        polish+=.63*track*s.cover(bridge,.19,aa);
        // Load marks from round bearing pads. These four shoes never roll.
        float foot=min(length(float2(P.x-1.62,q.y-1.63)),length(float2(P.x-10.28,q.y-1.51)));
        float bearing=s.cover(foot,.683,aa);
        scuff+=.18*bearing+.21*s.cover(abs(foot-.578),.052,aa);
        polish+=.86*bearing;
        // Wear at the lower stair and a walking path towards the station.
        float2 boot=P-float2(8.625,4.243);
        float shoe=s.stripe(float2(abs(boot.x)-.467,boot.y),float2(.114,.181),aa);
        float steps=length(boot*float2(.77,.54));
        float gait=abs(boot.y-2.76*(1.-exp(-max(0.,boot.x)*.63)));
        float path=(1.-smoothstep(.09,.78+.05*macro,gait))*smoothstep(-.41,.54,boot.x);
        scuff+=.28*shoe+.14*(1.-smoothstep(.16,1.08,steps))+path*(.043+.019*macro);
        polish+=.32*path+.29*shoe;
        float2 band=float2(P.x-18.85,P.y+14.);
        ochre=max(ochre,s.stripe(band,float2(.067,9.75),aa));
        float arrows=abs(frac((P.y+abs(P.x-21.174)*.65)*.564)-.5)*1.773;
        float caution=s.stripe(P-float2(21.174,-21.87),float2(1.03,2.3),aa);
        ochre=max(ochre,caution*s.cover(arrows,.162,aa));
        float walk=s.stripe(P-float2(21.,6.98),float2(5.93,1.36),aa);
        ochre=max(ochre,walk*s.cover(abs(abs(P.y-6.98)-1.24),.06,aa));
        ivory=max(ivory,walk*s.cover(abs(frac((P.x-17.8)*.769)-.5),.149,aa*.769));
        // A saw-cut patch at the tangent point. Cut through existing paint.
        float2 patch=abs(P-float2(20.69,-13.21))-float2(1.62,.89);
        float b=max(patch.x,patch.y);
        float fill=1.-smoothstep(-aa,aa,b);
        intensity=lerp(intensity,1.24+.023*macro,fill);
        ivory*=1.-fill;
        seam=lerp(seam,0.,fill);
        seam=max(seam,s.cover(abs(b),.011,aa));
    }
    // Sand settles in untrafficked corners.
    intensity*=1.+.12*(1.-smoothstep(-.14,1.06+.3*macro,edge));
}
else if(id> -1.5)
{
    float walk=s.stripe(P-float2(35.,7.),float2(8.,1.4),aa);
    ivory=max(ivory,walk*s.cover(abs(abs(P.y-7.)-1.30),.065,aa));
    polish+=.23*walk;
    float2 road=float2(P.x+34.54,P.y);
    float lane=s.cover(abs(road.x),3.33,aa);
    intensity*=1.-.203*lane;
    ochre=max(ochre,s.cover(abs(abs(road.x)-3.12),.081,aa));
    ivory=max(ivory,s.stripe(float2(road.x,frac(road.y*.185)*5.405-2.7),float2(.078,1.27),aa));
    scuff+=.074*s.cover(abs(abs(road.x)-1.93),.42,aa);
    polish+=.30*s.cover(abs(abs(road.x)-1.93),.31,aa);
    float2 marks=abs(P-float2(21.174,-31.));
    float tyre=abs(marks.x-.43);
    scuff+=.117*s.cover(tyre,.103,aa)*step(marks.y,6.);
    polish+=.49*s.cover(tyre,.096,aa)*step(marks.y,6.);
    float2 freight=P-float2(-34.5,22.);
    scuff+=.117*s.cover(abs(abs(freight.y)-.949),.156,aa)*step(abs(freight.x),7.65);
    ivory=max(ivory,s.stripe(float2(abs(P.y-31.1)-2.9,P.x),float2(.071,29.81),aa));
    intensity*=1.-.12*(1.-smoothstep(.07,1.7+.4*macro,edge));
}
else
{
    intensity*=1.-.127*s.cover(abs(P.x),5.96,aa);
    ochre=s.cover(abs(abs(P.x)-6.39),.105,aa);
    ivory=s.stripe(float2(P.x,frac(P.y*.18)*5.56-2.78),float2(.077,1.25),aa);
    polish+=.27*s.cover(abs(abs(P.x)-2.24),.37,aa);
}
float peel=saturate(.85+.22*grit-.66*scuff+.036*macro+.24*(n-.5)*saturate(1.-aa*5.));
float film=(1.-saturate(seam*1.15+.13*rim))*peel;
intensity*=(1.-.77*seam+.035*rim)*(1.-saturate(scuff));
return float4(lerp(intensity,1.,smoothstep(.92,4.,aa)),ivory*film,ochre*film,saturate(polish));
""",{'P':uv,'Site':site,'Grain':(stone,'RGB')},4,-651,-431)
    colour=custom("""
float id=round(Site.z);
float3 stone=id>=0.?float3(.137,.132,.123):(id> -1.5?float3(.242,.234,.217):float3(.200,.191,.163));
float grit=clamp(.712+6.76*dot(G,float3(.31,.51,.18)),.70,1.49);
float3 cast=stone*grit*B.x;
float3 paint=lerp(cast,float3(.708,.652,.507)*(.84+.125*grit),B.y);
return lerp(paint,float3(.721,.311,.042)*(.85+.15*grit),B.z);
""",{'Site':site,'G':(stone,'RGB'),'B':mask},3,-193,-465)
    prop(colour,'BASE_COLOR')
    prop(custom('return clamp(.763-.251*B.w-.127*max(B.y,B.z)-.129*(B.x-1.)+.065*(.5-N.z),.39,.88);',
                {'B':mask,'N':(bump,'RGB')},1,-189,70),'ROUGHNESS')
    prop(custom("""
float2 slab=(Site.z<-.5)?float2(4.3,4.):((Site.z>2.5)?float2(5.95,4.8125):float2(4.5,5.));
float2 d=(frac((P+.5*Site.xy)/slab+.5)-.5)*slab;
float2 normal=-sign(d)*.245*smoothstep(.002,.010,abs(d))*(1.-smoothstep(.013,.025,abs(d)));
normal*=1.-smoothstep(.013,.057,max(length(ddx(P)),length(ddy(P))));
return normalize(float3(N.xy*(.62-.265*B.w)+normal,max(.61,N.z)));
""",{'Site':site,'P':uv,'B':mask,'N':(bump,'RGB')},3,-205,364),'NORMAL')
    scalar(0.,'METALLIC')
    finish()

def gravel():
    start('M_DustShoulder')
    uv=coordinates(-1604,-520)
    path='/Game/Survey/Workshop/Finishes/T_Concrete_'
    fine=custom('return P*.956;',dict(P=uv),2,-1246,-657)
    scan=sample(path+'Color',fine,T.SAMPLERTYPE_COLOR,-891,-647)
    normal=sample(path+'Normal',fine,T.SAMPLERTYPE_NORMAL,-876,159)
    var=custom("""
float berm=sin(.45*P.x+.18*P.y)+.6*sin(.99*P.y-.214*P.x)+.5*sin(2.516*P.x+.44*P.y);
float d=clamp(.989+.043*berm+1.18*dot(C,float3(.26,.48,.26)),.82,1.15);
float edge=abs(P.x+43.);
float bed=smoothstep(1.7,5.9+.8*berm,edge);
float3 grit=float3(.167,.113,.082)*(.73+6.8*C);
return lerp(grit,float3(.292,.134,.083)*d,bed);
""",{'P':uv,'C':(scan,'RGB')},3,-245,-618)
    prop(var,'BASE_COLOR')
    prop(custom('return normalize(float3(1.97*N.xy,N.z));',{'N':(normal,'RGB')},3,-214,199),'NORMAL')
    scalar(.864,'ROUGHNESS')
    scalar(0.,'METALLIC')
    finish()
def glass():
    start('M_ServiceWindow')
    uv=coordinates()
    pane=custom("""
float2 d=abs(frac(P/float2(1.54,2.75))-.5);
float curtain=smoothstep(.21,.46,d.x)*.014;
return float3(.045,.102,.127)*(.72+.12*P.y)+curtain;
""",dict(P=uv),3,-306,-526)
    prop(pane,'BASE_COLOR')
    scalar(.166,'ROUGHNESS')
    scalar(0.,'METALLIC')
    scalar(.64,'SPECULAR')
    finish()
def lamps():
    start('M_LowMarker')
    prop(node(u.MaterialExpressionConstant3Vector,-288,-513,constant=u.LinearColor(.32,.65,.62,1.)),'BASE_COLOR')
    prop(node(u.MaterialExpressionConstant3Vector,-293,-17,constant=u.LinearColor(.118,.322,.213,1.)),'EMISSIVE_COLOR')
    scalar(.303,'ROUGHNESS')
    scalar(0.,'METALLIC')
    finish()
    start('M_ServiceDiffuser')
    prop(node(u.MaterialExpressionConstant3Vector,-299,-507,constant=u.LinearColor(.68,.574,.352,1.)),'BASE_COLOR')
    prop(node(u.MaterialExpressionConstant3Vector,-300,-72,constant=u.LinearColor(2.58,1.151,.391,1.)),'EMISSIVE_COLOR')
    scalar(.431,'ROUGHNESS')
    scalar(0.,'METALLIC')
    finish()
def lane():
    start('M_HaulLane')
    uv=coordinates(-1421,-551)
    path='/Game/Survey/Workshop/Finishes/T_Concrete_'
    tex=custom('return P*.47;',dict(P=uv),2,-1226,-693)
    scan=sample(path+'Color',tex,T.SAMPLERTYPE_COLOR,-892,-660)
    normal=sample(path+'Normal',tex,T.SAMPLERTYPE_NORMAL,-889,268)
    lines=custom("""
float u=P.x,y=abs(P.y);
float aa=max(.002,.54*max(length(ddx(P)),length(ddy(P))));
float fine=sin(.28*u+P.y*.367)+.53*sin(.67*u+P.y*.245);
float pair=abs(abs(y-1.843+.064*fine)-.787);
float tyres=(1.-smoothstep(.121,.227+aa,pair))*.67+(1.-smoothstep(.163,.35+aa,pair))*.33;
float lip=1.-smoothstep(.055,.102+aa,abs(y-3.467));
float centre=(1.-smoothstep(.061,.102+aa,y))*smoothstep(.483,.54,frac(u*.17));
float bar=(1.-smoothstep(.013,.027+aa,abs(frac(u*.125+.5)-.5)*8.))*(1.-smoothstep(.014,.21,aa));
float dirt=smoothstep(2.87,4.49,y+fine*.142);
float age=1.+.046*fine+.052*sin(.031*u);
return float4(saturate(lip+centre)*(1.-smoothstep(.18,.72,aa))*(1.-bar),tyres,dirt,age*(1.-bar*.67));
""",dict(P=uv),4,-634,-273)
    prop(custom("""
float3 macadam=float3(.092,.084,.079)*(.822+6.16*G)*B.w*(1.-.147*B.y);
float3 wear=lerp(macadam,float3(.221,.120,.084)*(.76+4.62*G),B.z);
return lerp(wear,float3(.642,.44,.203)*(.90+G),.85*B.x);
""",{'G':(scan,'RGB'),'B':lines},3,-256,-568),'BASE_COLOR')
    prop(custom('return .713+.135*B.z-.105*B.x-.078*B.y;',dict(B=lines),1,-227,-174),'ROUGHNESS')
    prop(custom('return normalize(float3(N.xy*.92,N.z));',{'N':(normal,'RGB')},3,-231,233),'NORMAL')
    scalar(0.,'METALLIC')
    finish()
def bay():
    start('M_ServiceFloor')
    uv=coordinates(-1480,-590)
    pos=custom("return (UV-float2(0.,1.))*1.589999795;",dict(UV=uv),2,-1207,-437)
    tile=custom('return P*.421;',dict(P=pos),2,-1037,-646)
    path='/Game/Survey/Workshop/Finishes/T_Concrete_'
    scan=sample(path+'Color',tile,T.SAMPLERTYPE_COLOR,-746,-788)
    normal=sample(path+'Normal',tile,T.SAMPLERTYPE_NORMAL,-754,336)
    mask=custom("""
float2 xy=P+float2(64.,34.);
float2 step=float2(8.,6.8);
float2 index=floor(xy/step);
float2 cut=(frac(xy/step+.5)-.5)*step;
float px=max(.0005,.54*max(length(ddx(P)),length(ddy(P))));
float joint=(1.-smoothstep(.005,.014+px,min(abs(cut.x),abs(cut.y))))*(1.-smoothstep(.05,.26,px));
float age=frac(sin(dot(index,float2(24.53,71.72)))*893.4);
float walkway=abs(abs(P.x)-40.);
float work=1.-smoothstep(1.1,2.1,walkway);
float spill=sin(.557*P.x+.69*P.y)+.45*sin(P.x*1.671-P.y*.991)+.2*sin(3.06*P.x+2.07*P.y);
float wheels=1.-smoothstep(.063,.218+px,abs(abs(P.x+.118*spill)-1.637));
float polished=max(wheels*(1.-smoothstep(9.,24.,P.y)),work*.67);
float repair=smoothstep(.77,.85,age)*.088;
return float4((.868+.113*age+.026*spill-repair)*(1.-joint*.631)*(1.-.166*polished),work,polished,joint);
""",dict(P=pos),4,-681,-361)
    prop(custom("""
float lum=clamp(.843+4.45*dot(G,float3(.32,.53,.15)),.75,1.24);
return lerp(float3(.294,.257,.215),float3(.123,.174,.158),A.y*.65)*A.x*lum;
""",{'G':(scan,'RGB'),'A':mask},3,-207,-527),'BASE_COLOR')
    prop(custom('return .562-.159*A.z+.2*A.w;',dict(A=mask),1,-217,-51),'ROUGHNESS')
    prop(custom('return normalize(float3(N.xy*.415,N.z));',{'N':(normal,'RGB')},3,-236,201),'NORMAL')
    scalar(0.,'METALLIC')
    finish()
if __name__=='__main__' and os.getenv('FIELDWORK_BAY_ONLY'):
    bay()
    gravel()
elif __name__=='__main__':
    deck()
    bay()
    lane()
    if not os.getenv('FIELDWORK_TARMAC_ONLY'):
        gravel()
        glass()
        lamps()
