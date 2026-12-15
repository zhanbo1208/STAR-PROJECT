"""Civic building envelopes and connections through the valley."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from FieldworkMaterials import *
from InstallDistrict import window

path='/Game/Survey/Architecture/Finishes/T_'
def physical(uv,base):
    layer='/Game/Survey/Workshop/Finishes/T_Concrete_' if base=='Aggregate' else path+base
    scan=sample(layer+'Color',uv,T.SAMPLERTYPE_COLOR,-675,-825)
    normal=sample(layer+'Normal',uv,T.SAMPLERTYPE_NORMAL,-627,299)
    return (scan,'RGB'),(normal,'RGB')
def cladding():
    start('M_RollForm')
    site=instance(0,(3.36,.63,.1),-1260,-307)
    uv=coordinates()
    # Each prefabricated bay has a local coordinate. Protect service fronts
    # from the roof treatment by assigning only ivory cap and ceramic slots.
    uvw=custom('return UV*.48/2.7;',dict(UV=uv),2,-899,-730)
    tex,n=physical(uvw,'Cladding')
    mask=custom("""
float2 tile=(UV-float2(0.,1.))*float2(.48,-.48);
float px=max(max(length(ddx(tile)),length(ddy(tile))),.001);
float2 span=tile/float2(1.5,5.4);
float2 seam=abs(frac(span+.5)-.5)*float2(1.5,5.4);
float joins=(1.-smoothstep(.012,.034+px*.5,min(seam.x,seam.y)))*(1.-smoothstep(.021,.72,px));
float2 cell=floor(span);
float pane=frac(sin(dot(cell,float2(51.831,90.471))+Site.z*8.)*531.3);
float weather=.33*sin(.34*tile.y+5.6*Site.x)+.21*sin(dot(tile,float2(.094,.54)))+.24*cos(.063*tile.x);
float stain=(.76*exp(-1.5*abs(tile.y))+.38*smoothstep(17.,29.,abs(tile.y))+.27*weather);
return float3(joins,saturate(stain),.73+.36*lerp(.48,pane,1.-smoothstep(.68,4.,px))+.12*weather);
""",dict(UV=uv,Site=site),3,-598,-262)
    prop(custom("""
float age=.59*Site.y+.41*frac(Site.x);
float3 plane=age<.235?float3(.058,.091,.101):
    age<.39?float3(.101,.147,.144):age<.56?float3(.164,.151,.124):
    age<.69?float3(.258,.24,.213):age<.81?float3(.402,.384,.314):float3(.208,.083,.047);
float3 oxides=lerp(plane,float3(.171,.104,.068),B.y*.74);
return oxides*(.79+.52*dot(Scan,float3(.27,.57,.16)))*B.z*(1.-.65*B.x);
""",dict(Site=site,B=mask,Scan=tex),3,-202,-462),'BASE_COLOR')
    prop(custom('return .335+.134*Site.z+.073*B.x+.27*B.y+.33*max(0.,1.-B.z);',dict(Site=site,B=mask),1,-203,-100),'ROUGHNESS')
    scalar(0.,'METALLIC')
    prop(custom('return normalize(float3(N.xy*.49,max(.52,N.z)));',{'N':n},3,-152,254),'NORMAL')
    finish()

def pier():
    start('M_LimeBand')
    site=instance(0,(1.36,.59,.23),-1222,-307)
    uv=coordinates()
    tex,n=physical(uv,'Limestone')
    pattern=custom("""
float2 m=(UV-float2(0.,1.))*float2(2.,-2.);
float px=max(length(ddx(m)),length(ddy(m)));
float2 edge=abs(frac(m/float2(3.5,1.9)+.5)-.5)*float2(3.5,1.9);
float crack=(1.-smoothstep(.006,.015+px*.46,min(edge.x,edge.y)))*(1.-smoothstep(.035,.3,px));
float streak=.5+.3*sin(5.11*m.x+7.23*Site.x)+.2*cos(1.7*m.x-.2*m.y+3.73*Site.y);
float dirt=exp(-1.39*edge.y)*(.17+.79*streak)*(1.-smoothstep(.05,.8,px));
float stone=dot(Scan,float3(.21,.71,.08));
return float3(.67+.88*stone,dirt,crack);
""",dict(UV=uv,Site=site,Scan=tex),3,-613,-333)
    prop(custom("""
float zone=floor(Site.x);
float seed=frac(Site.x);
float3 lime=float3(.381,.322,.243);
float3 neutral=float3(.38,.395,.347);
float3 stone=lerp(lime,neutral,Site.y);
if(zone==0.)stone=lerp(float3(.147,.068,.043),float3(.34,.213,.139),Site.y);
if(zone==1.)stone=lerp(float3(.29,.25,.198),float3(.54,.509,.434),Site.y);
if(zone==2.)stone=lerp(float3(.153,.151,.121),float3(.457,.388,.337),Site.y);
if(zone==3.||zone==4.)stone=lerp(float3(.08,.094,.083),float3(.197,.178,.16),Site.y);
if(zone==5.)stone=lerp(float3(.176,.247,.242),float3(.469,.479,.45),Site.y);
return stone*(.72+.52*seed)*B.x*(1.-B.y*.34-B.z*.41);
""",dict(B=pattern,Site=site),3,-184,-498),'BASE_COLOR')
    prop(custom('return clamp(.76+.076*B.z-.14*B.y+.15*(B.x-.88),.49,.88);',dict(B=pattern),1,-189,-90),'ROUGHNESS')
    scalar(0.,'METALLIC')
    prop(custom('return normalize(float3(N.xy*.51,max(.42,N.z)));',dict(N=n),3,-154,279),'NORMAL')
    finish()

def streets(on_terrain=False,avenue=False):
    start('M_AvenueAsphalt' if avenue else 'M_BasinHighway' if on_terrain else 'M_EstateRoad',not on_terrain)
    uv=coordinates()
    if avenue:
        loc=custom("""
float2 m=(UV-float2(0.,1.))*1.589999795;
return float3(m.x+16.,m.y<0.?m.y+23.8:m.y-10.,9.15);
""",dict(UV=uv),3,-935,-266)
    elif on_terrain:
        span=node(u.MaterialExpressionTextureCoordinate,-1380,-214,coordinate_index=1)
        loc=custom('return float3(UV,Profile.x);',dict(UV=uv,Profile=span),3,-931,-261)
    else:
        span=instance(0,(111.,15.,.469),-1450,-281)
        loc=custom('return float3(UV.x*Size.x,(UV.y-.5)*Size.y,.5*Size.y);',dict(UV=uv,Size=span),3,-928,-247)
    texcoords=custom('return Lane.xy*.425;',dict(Lane=loc),2,-823,-777)
    tex,n=physical(texcoords,'Aggregate')
    bands=custom("""
float u=Lane.x;
float v=abs(Lane.y);
float w=Lane.z;
float px=max(.001,max(length(ddx(Lane.xy)),length(ddy(Lane.xy))));
float lip=1.-smoothstep(.083,.146+px*.36,abs(v-w+.74));
float dashes=(1.-smoothstep(.052,.152+px*.42,v))*step(.53,frac(u/8.));
float zipper=(1.-smoothstep(.036,.122+px*.45,abs(v-w*.5)))*step(.46,frac(u/7.))*step(8.3,w);
float joints=(1.-smoothstep(.011,.024+px*.41,abs(frac(.5+u/11.)-.5)*11.));
float variation=.33*sin(.27*u+.38*Lane.y)+.18*cos(.59*Lane.y-.47*u)+.17*sin(.87*Lane.y+.055*u);
float rubber=abs(abs(v-max(1.73,min(3.17,.47*w))+.097*sin(u*.136))-1.02);
float tread=exp(-4.7*rubber*rubber);
float dust=saturate(variation*.166+.78*smoothstep(w*.63-.89,w+.7,v+variation)+.06);
float fade=(1.-smoothstep(.18,2.18,px));
return float3(saturate(.79*lip+.82*dashes+.53*zipper)*fade*step(4.85,w)*(1.-step(12.2,w)),
    dust,1.-.22*tread-.33*joints*(1.-smoothstep(.023,.36,px))+.045*variation);
""",dict(Lane=loc),3,-642,-240)
    prop(custom("""
float3 surface=Lane.z>12.2?float3(.073,.074,.072):Lane.z>8.1?float3(.027,.03,.033):
                 Lane.z>5.7?float3(.054,.05,.045):float3(.096,.081,.068);
float3 dirt=float3(.163,.091,.057);
float lithic=.78+6.72*dot(Stone,float3(.26,.63,.11));
float3 mix=lerp(surface,dirt,B.y*.82);
return lerp(mix,float3(.563,.431,.201),B.x*.86)*lithic*B.z;
""",dict(Lane=loc,B=bands,Stone=tex),3,-171,-546),'BASE_COLOR')
    prop(custom('return saturate(.556+.24*B.y+.17*B.z-.22*B.x);',dict(B=bands),1,-200,-138),'ROUGHNESS')
    prop(custom('return normalize(float3(N.xy*.89,max(.42,N.z)));',dict(N=n),3,-145,326),'NORMAL')
    scalar(0.,'METALLIC')
    finish()

if __name__=='__main__':
    cladding()
    pier()
    streets()
    streets(True)
    streets(avenue=True)
    window()
