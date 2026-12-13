"""Kilometre-scale street hierarchy and metre-scale shop windows."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from FieldworkMaterials import *

def terrace():
    start('M_Terrace')
    # Data = lease width and depth in metres, land use plus fractional tone.
    uv=coordinates()
    site=instance(0,(142.,112.,.15),-1420,-300)
    conditions=instance(3,(.1,.05,.5),-1420,-86)
    tiles=custom('return UV*Site.xy/2.65;',dict(UV=uv,Site=site),2,-825,-586)
    path='/Game/Survey/Workshop/Finishes/T_Concrete_'
    scan=sample(path+'Color',tiles,T.SAMPLERTYPE_COLOR,-616,-764)
    normal=sample(path+'Normal',tiles,T.SAMPLERTYPE_NORMAL,-617,200)
    bands=custom("""
float2 xy=(UV-.5)*Site.xy;
float2 edges=(.5-abs(UV-.5))*Site.xy;
float border=min(edges.x,edges.y);
float2 span=float2(6.,4.8);
float2 grid=(xy+.5*Site.xy)/span;
float2 cell=floor(grid);
float2 grooves=abs(frac(grid+.5)-.5)*span;
float px=max(.002,max(length(ddx(xy)),length(ddy(xy))));
float wear=frac(sin(dot(cell,float2(51.83,90.47))+Local.z*10.)*1523.);
float joint=(1.-smoothstep(.009,.02+px*.47,min(grooves.x,grooves.y)))*(1.-smoothstep(.03,.44,px));
float lane=(1.-smoothstep(.09,.21+px*.45,abs(edges.y-3.8)))*(1.-smoothstep(.28,1.26,px));
float grate=(1.-smoothstep(.1,.32+px*.45,abs(edges.x-1.13)))*(1.-smoothstep(.28,1.66,px));
float modulation=.37*sin(.065*xy.x+.1*xy.y)+.24*sin(.12*xy.x-.33*xy.y)+.19*sin(.31*xy.x+.155*xy.y);
float feather=lerp(1.5,27.,Local.x)*(.88+modulation*.54);
float dust=1.-smoothstep(.03,feather,border);
float age=1.+.085*modulation+.14*(wear-.5)*(1.-smoothstep(1.,4.,px));
return float3(saturate(joint*.81+grate),age+.54*lane,dust);
""",dict(UV=uv,Site=site,Local=conditions),3,-605,-298)
    colour=custom("""
float zone=floor(Site.z+.0001);
float tint=frac(Site.z);
float3 base=float3(.119,.093,.072);
if(zone==1.)base=float3(.181,.169,.139);
if(zone==2.)base=float3(.117,.119,.108);
if(zone==3.)base=float3(.081,.079,.072);
if(zone==4.)base=float3(.066,.057,.047);
if(zone==5.)base=float3(.132,.145,.144);
float3 soil=float3(.176,.107,.069);
float3 asphalt=lerp(base,soil,saturate(Local.x*.71+B.z*.68+.15*Local.y));
float aggregate=.76+6.8*dot(Stone,float3(.3,.56,.14));
return lerp(asphalt*aggregate*B.y*(.76+.42*tint),float3(.026,.024,.021),B.x);
""",{'Site':site,'Local':conditions,'B':bands,'Stone':(scan,'RGB')},3,-201,-524)
    prop(colour,'BASE_COLOR')
    prop(custom('return saturate(.68+.15*B.z+.14*B.x+.04*Local.z);',dict(B=bands,Local=conditions),1,-261,105),'ROUGHNESS')
    prop(custom('return normalize(float3(N.xy*.94,max(.65,N.z)));',{'N':(normal,'RGB')},3,-242,368),'NORMAL')
    scalar(0.,'METALLIC')
    finish()
def window():
    start('M_WorkroomWindows')
    uv=coordinates()
    # Registered glass has one UV repeat per metre, with 3.8 m storeys.
    site=instance(0,(1.23,.49,.51),-1430,-320)
    storey=interpolator(node(u.MaterialExpressionPerInstanceRandom,-1250,-144),-984,-144)
    sun=node(u.MaterialExpressionSkyAtmosphereLightDirection,-951,468)
    seed=custom('return frac(Site.x);',dict(Site=site),1,-816,-561)
    camera=node(u.MaterialExpressionCameraVectorWS,-1085,50)
    view=node(u.MaterialExpressionTransform,-848,140)
    world=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD
    tangent=u.MaterialVectorCoordTransform.TRANSFORM_TANGENT
    view.set_editor_property('transform_source_type',world)
    view.set_editor_property('transform_type',tangent)
    connect(camera,view,'')
    normal=node(u.MaterialExpressionPixelNormalWS,-705,320)
    room=custom("""
float2 g=float2(UV.x,UV.y-1.)/float2(3.,3.8);
float2 f=frac(g);
float2 id=floor(g);
float m=frac(sin(dot(id,float2(13.478,55.191))+Block*71.21)*1701.+FloorId*.91);
float band=frac(sin(dot(float2(floor(id.x*.25),id.y),float2(61.733,22.329))+Block*48.17)*2017.);
// From the glazed opening to the first hit on the jamb, soffit or back
// wall. UV V points downwards. Distances are in unscaled module metres.
float2 dr=-Ray.xy/(max(.042,abs(Ray.z))*float2(3.,3.8));
float2 leave=lerp(f,1.-f,step(0.,dr))/max(abs(dr),.0001);
float alcove=1.65+1.15*band;
float hit=min(alcove,min(leave.x,leave.y));
float2 farWall=f+dr*hit;
float2 edge=min(f,1.-f);
float px=max(length(ddx(g)),length(ddy(g)));
float frame=smoothstep(.017,.024+px*.72,edge.x)*smoothstep(.089,.113+px*.61,edge.y);
float blind=step(.49,m)*(1.-smoothstep(.12+.51*band,.141+.51*band+px,f.y));
float back=smoothstep(alcove-.19,alcove,hit);
float fascia=smoothstep(.12,.26,farWall.y)*(1.-smoothstep(.5,.78,farWall.y));
float jamb=lerp(.42,.76,step(leave.y,leave.x));
float alcoveLight=.32+.21*fascia+.29*smoothstep(.04,.5,farWall.y);
float depth=lerp(jamb,alcoveLight,back)*(.65+.41*band);
depth=lerp(depth,1.11,blind);
float use=floor(Site.x);
float quota=use==2.?.39:use==0.?.25:use==5.?.23:use==1.?.16:.10;
quota=clamp(quota+FloorId*.21-.10+.13*Site.y-.065,.04,.6);
float lit=smoothstep(1.-quota,1.10-quota,band+.11*m)*frame;
lit*=lerp(.44+.56*fascia,.54,blind)*(.55+.43*back+.13*depth);
float slot=1.-smoothstep(.038,.061+px,abs(farWall.y-.188));
lit+=lit*.58*slot*back*(1.-blind)*(1.-smoothstep(.03,.13,px));
float close=1.-smoothstep(.22,.63,px);
return lerp(float3(.82,.65,quota*.31),float3(frame,depth,lit),close);
""",dict(UV=uv,Ray=view,Block=seed,FloorId=storey,Site=site),3,-520,-354)
    prop(custom("""
float3 pane=lerp(float3(.014,.047,.05),float3(.055,.096,.104),Block);
return lerp(float3(.044,.043,.039),pane*(.64+.68*Room.y),Room.x);
""",dict(Room=room,Block=seed),3,-186,-560),'BASE_COLOR')
    prop(custom('return .42-.17*Room.x+.048*Room.y;',dict(Room=room),1,-186,-186),'ROUGHNESS')
    prop(custom("""
float dark=1.-smoothstep(-.12,.14,Sun.x);
float3 lamp=lerp(float3(.55,.74,.74),float3(1.,.51,.21),saturate(Block+.32*(floor(Site.x)==2.)));
float shelter=1.-smoothstep(-.24,.51,dot(Sun,Normal));
float3 bounce=lerp(float3(.012,.019,.021),float3(.027,.026,.019),Site.y);
return bounce*(.58+.64*shelter)*Room.x*Room.y*(1.-dark)+(.168+.114*shelter+.63*dark)*Room.z*lamp;
""",dict(Room=room,Block=seed,Sun=sun,Site=site,Normal=normal),3,-186,92),'EMISSIVE_COLOR')
    scalar(0.,'METALLIC',450)
    scalar(.55,'SPECULAR',330)
    finish()
if __name__=='__main__':
    if '-WindowsOnly' not in u.SystemLibrary.get_command_line():
        terrace()
    window()
