"""Surfaces in rotating local space. Fine patterns are filtered at distance."""
import unreal as u

paint="""
    static const float3 paint[64]={
     float3(.78,.74,.64),float3(.32,.42,.45),float3(.041,.08,.086),float3(.038,.04,.047),
     float3(.28,.166,.078),float3(.398,.205,.093),float3(.24,.105,.04),float3(.012,.019,.021),
     float3(.028,.122,.115),float3(.036,.076,.044),float3(.495,.089,.038),float3(.95,.454,.039),
     float3(.28,.49,.56),float3(.17,.028,.014),float3(.028,.054,.091),float3(.49,.389,.262),
     float3(.06,.10,.13),float3(.26,.82,.85),float3(1.,.493,.116),float3(.94,.85,.74),
     float3(.078,.29,.36),float3(.074,.081,.084),float3(.67,.527,.331),float3(.61,.229,.08),
     float3(.039,.137,.031),float3(.157,.253,.036),float3(.08,.179,.033),float3(.113,.071,.043),
     float3(.79,.756,.696),float3(.059,.322,.25),float3(.61,.356,.109),float3(.91,.47,.098),
     float3(.376,.184,.083),float3(.571,.51,.426),float3(.119,.118,.11),float3(.157,.232,.206),
     float3(.97,.513,.043),float3(.692,.298,.011),float3(.977,.732,.129),float3(.426,.175,.014),
     float3(.05,.17,.19),float3(.041,.103,.173),float3(.071,.111,.172),float3(.62,.572,.481),
     float3(.536,.155,.091),float3(1.,.59,.225),float3(.954,.869,.731),float3(.205,.084,.033),
     float3(.139,.22,.211),float3(.381,.29,.19),float3(.546,.477,.373),float3(.817,.737,.623),
     float3(.871,.46,.033),float3(.496,.273,.136),float3(.621,.292,.024),float3(.017,.086,.018),
     float3(.042,.146,.038),float3(.133,.227,.067),float3(.78,.341,.281),float3(.414,.308,.209),
     float3(.685,.583,.407),float3(.17,.15,.115),float3(.91,.782,.495),float3(.721,.739,.627)
    };
    float2 atlas=ST*float2(8,4);
    int id=clamp(int(floor(atlas.x)+8*floor(atlas.y)),0,63);
    float2 panel=saturate((frac(atlas)-.08)/.84);
    float3 c=paint[id];
    float2 p=Metres;
    float2 fp=max(fwidth(p),.00001);
    float w=max(fp.x,fp.y);
    bool metal=id==2||id==3||id==4||id==7||id==8||id==23||id==30;
    bool wood=id==5||id==6||id==32||id==47;
    bool textile=id==14||id==15||id==22||id==42||id==44||id==48||id==49||id==51||id==53||id==59||id==60;
    bool stone=id==33||id==50;
    bool fan=(id>=36&&id<=39)||id==54;
    bool leaf=(id>=24&&id<=26)||(id>=55&&id<=57);
    bool glaze=id==28||id==41||id==63;
    // Select a physical repeat size and one of four measured-height channels.
    float2 freq=wood?float2(.608,1.471):textile?float2(3.15,3.15):id==27?float2(1.38,.67):float2(.774,.774);
    float4 k=wood?float4(1,0,0,0):textile?float4(0,0,0,1):id==27?float4(0,0,1,0):float4(0,1,0,0);
    float2 tex=p*freq;
    if(id==32)tex.x+=.167*floor(p.y*5.21);
    float2 dx=ddx(p)*freq,dy=ddy(p)*freq;
    float4 fields=Texture2DSampleGrad(Relief,ReliefSampler,tex,dx,dy);
    float materialHeight=dot(fields,k);
    float pattern=materialHeight-.5;
    float2 slope;
    slope.x=materialHeight-dot(Texture2DSampleGrad(Relief,ReliefSampler,tex+float2(.001953125,0),dx,dy),k);
    slope.y=materialHeight-dot(Texture2DSampleGrad(Relief,ReliefSampler,tex+float2(0,.001953125),dx,dy),k);
    slope*=(id==27?1.52:(textile?.71:(wood?.51:(glaze?.066:(metal?.12:.34)))));
    slope*=1.-smoothstep(.012,.078,w);
    float4 aging=Texture2DSampleGrad(Relief,ReliefSampler,p*.155,dx*.22,dy*.22)-.5;
    float m=.812+pattern*(id==27?1.32:(wood?.692:textile?.454:stone?.49:.246))+.162*aging.y;
    float rough=metal?.342:(glaze?.211:(textile?.856:wood?.488:stone?.549:.607));
    float rim=.5-max(abs(panel.x-.5),abs(panel.y-.5));
    float rimWidth=max(.0001,fwidth(rim));
    float nearEdge=1.-smoothstep(.003,.046,rim);
    if(metal||stone||id==0||id==43||wood){
        float patina=saturate(.58+.86*aging.z+.32*pattern);
        float chip=(1.-smoothstep(.0006,.009+rimWidth,rim))*saturate(1.-11.*rimWidth);
        m*=1.-(nearEdge*.19+chip*.27)*patina;
        if(metal||id==43||id==0){
            float worn=smoothstep(.154,.52,.51*aging.y+.47*fields.g-.21+.09*aging.z);
            c=lerp(c,float3(.251,.143,.086),saturate(.17*worn+.67*chip*patina));
            rough+=.149*nearEdge*patina;
        }
    }
    if(wood){
        c*=1.+float3(.16,.32,.46)*pattern;
        if(id==32){
            float2 board=p*float2(.592,5.21);
            board.x+=floor(board.y)*.426;
            float2 halfTile=frac(board)-.5;
            float2 dist=.5-abs(halfTile);
            float2 gap=1.-smoothstep(.0,.012+fwidth(board),dist);
            float2 tapered=gap*saturate(1.-fwidth(board)*1.48);
            m*=(1.-.71*max(tapered.x,tapered.y))*(.869+.208*frac(floor(board.x)*.17+floor(board.y)*.387));
            slope+=.175*sign(halfTile)*tapered;
        }
    }
    if(id==41||id==21) {
        float2 t=p*(id==41?float2(5,10):float2(45,21));
        if(id==41)t.x+=floor(t.y)*.5;
        float2 f=max(fwidth(t),.00001);
        float2 d=frac(t)-.5;
        float2 lineGap=.5-abs(d);
        float2 grout=(1.-smoothstep(.002,f+.016,lineGap))*saturate(1.-f);
        float g=max(grout.x,grout.y);
        float variation=frac(dot(floor(t),float2(.31632,.48713)));
        m*=.841+.24*variation;
        if(id==41){
            c=lerp(c,float3(.309,.271,.196),g*.72);
            slope+=.271*sign(d)*(1.-smoothstep(.015,.049+f,lineGap))*saturate(1.-2.*f);
            rough+=.37*g;
        }else m*=1.-.83*g;
    }
    if(fan||leaf){
        // UVs are continuous from leaf base to tip, including the fan lobes.
        float2 uv=float2(panel.x,1.-panel.y);
        float mid=abs(uv.x-.5);
        float lines=fan?atan2(uv.x-.5,.051+uv.y)*26.:uv.y*9.-mid*3.43;
        float vein=(1.-smoothstep(.018,.111,abs(frac(lines)-.5)))*saturate(1.-fwidth(lines));
        float spine=1.-smoothstep(.005,.03+fwidth(mid),mid);
        m*=(.718+.387*uv.y+.202*vein+.28*spine+.079*sin(uv.x*16.+uv.y*3.1));
        if(fan)c=lerp(c,float3(.994,.761,.29),.114*smoothstep(.3,1.,uv.y))*float3(.897,.804,.621);
        else c=lerp(c,float3(.34,.356,.066),.17*uv.y+.068*spine);
        slope+=float2(.195*sign(uv.x-.5),.04);
        rough=.588;
    }
    if(textile){
        if(id==59||id==49){
            float t=(p.x+p.y)*15.;
            m*=.855+.214*smoothstep(.34,.56,frac(t))*saturate(1.-fwidth(t));
        }
        if(id==42)m*=.91+.14*abs(sin(p.x*39.+p.y*30.))*saturate(1.-23.*w);
    }
#if TIDEPORT
    // All detail uses metre UVs. The surfaces follow their local deck even in a
    // reflection pass. Use gradients before any jumps in a tile or cell index.
    float2 dpx=ddx(p), dpy=ddy(p);
    float4 pore=Texture2DSampleGrad(Relief,ReliefSampler,p*4.37,dpx*4.37,dpy*4.37)-.5;
    if(stone){
        float2 deck=float2(p.x,1.-p.y);
        float2 t=deck/float2(1.19,.886);
        float2 fw=max(fwidth(t),.0001);
        float2 e=frac(t)-.5;
        float2 edge=.5-abs(e);
        float2 joint=(1.-smoothstep(.001,.0042+fw,edge))*saturate(1.-7.*fw);
        float2 bevel=(1.-smoothstep(.002,.014+fw,edge))*saturate(1.-5.*fw);
        float grout=max(joint.x,joint.y);
        float seed=frac(41.629*frac(dot(floor(t),float2(.28373,.13791))));
        float mineral=smoothstep(.024,.27,fields.y*.53+aging.y*.67+pore.y*.29);
        float veins=(1.-smoothstep(.0,.055+w,abs(aging.y+pattern*.162+.064*pore.y-.05)))*saturate(1.-14.*w);
        float inclusions=smoothstep(.079,.17,pore.y+.06*pattern);
        c=lerp(float3(.38,.309,.242),float3(.688,.615,.497),.47+.39*mineral+.22*seed);
        c*=1.-.087*veins-.41*inclusions+.167*pore.a;
        c=lerp(c,float3(.162,.132,.104),grout*.83);
        m*=.798+.221*seed;
        rough=.321+.052*seed+.147*grout+.236*inclusions;
        slope+=.156*sign(e)*bevel+.13*pore.yz;
    }
#if !CANOPY
    // The two halves of the map are at different elevations in the SAME deck
    // coordinates. Only the walking finishes receive a projected sun mask.
    bool upper=Lightwell>2.5;
    if(upper) {
        // Warm oiled teak, burnished edges and a bottle-green upholstered booth.
        if(wood) {
            c*=float3(.716,.611,.532);
            rough-=.078;
        }
        if(id==30 || id==4) {
            c*=float3(.85,.752,.679);
            rough-=.106;
        }
        if(id==56 && Lightwell<3.5) {
            float2 weave=p*float2(74.,105.);
            float thread=sin(weave.x)*sin(weave.y)*saturate(1.-31.*w);
            c=float3(.028,.066,.054)*(1.+.165*thread+.49*aging.a);
            rough=.81+.042*thread;
        }
    }
    if(Lightwell>.5 && (upper?id==32:stone)) {
        bool wing=Lightwell-(upper?2.:0.)>1.5;
        float2 deck=float2(p.x,1.-p.y);
        float2 bounds=wing?float2(12.,24.):float2(24.,24.);
        float2 at=(deck+(wing?float2(13.,-1.):float2(1.,23.)))/bounds;
        at=clamp(at,.001,.999)*float2(.5,1.)+float2(upper?.5:0.,0.);
        bounds.x*=2.;
        float4 sky=Texture2DSampleGrad(SkyMap,SkyMapSampler,at,float2(dpx.x,-dpx.y)/bounds,float2(dpy.x,-dpy.y)/bounds);
        float sun=wing?sky.g:sky.r;
        float contact=wing?sky.a:sky.b;
        float mask=saturate(contact*1.065);
        c*=lerp(upper?float3(.386,.394,.426):float3(.214,.239,.277),
                upper?float3(1.531,1.296,1.063):float3(1.311,1.184,1.027),sun)*mask;
        rough+=.13*(1.-mask)-(upper?.105*sun:0.);
    }
#endif
    if(wood){
        float2 grain=p*float2(1.385,3.286);
        float ray=Texture2DSampleGrad(Relief,ReliefSampler,grain,ddx(grain),ddy(grain)).r-.5;
        c*=1.+.541*ray+.347*pattern;
        slope.y+=.129*ray;
        rough+=.236*ray;
    }
    if(id==27){
        c*=float3(.869,.782,.604)*(1.+.8*pore.z+.366*aging.g);
        slope+=pore.zy*.297;
        rough=.876;
    }
    if(leaf){
        float2 uv=panel;
        float dist=abs(uv.x-.5);
        float node=uv.y*10.7+dist*3.7+sin(uv.y*51.)*.074;
        float mid=(1.-smoothstep(.004,.026+fwidth(dist),dist))*saturate(1.-fwidth(dist)*6.);
        float vein=(1.-smoothstep(.011,.087,abs(frac(node)-.5)))*saturate(1.-fwidth(node));
        float margin=smoothstep(.395,.514,dist)*saturate(1.-fwidth(dist)*4.);
        c*=float3(.87,.945,.732)*(1.+.281*vein+.336*mid+.328*pore.g);
        c+=float3(.097,.088,.016)*margin*(id==57?.951:.22);
        slope+=float2(.086*sign(uv.x-.5),.102*vein);
        rough=.416+.21*dist+.173*pattern;
    }
    if(glaze||id==46){
        c*=1.+.189*aging.g+.139*pore.g;
        rough=.28+.186*pattern;
    }
    if(metal||id==0||id==43||id==11){
        float oxide=smoothstep(.046,.248,aging.z*.62+fields.y*.114+pore.z*.212);
        float exposed=saturate(.71*nearEdge+.073);
        float flake=exposed*oxide*saturate(1.-12.*w);
        c=lerp(c,float3(.093,.065,.049),.45*flake);
        c*=1.+.26*aging.g+.142*pore.x+.172*pattern;
        rough+=.219*flake+.126*pore.y;
        slope+=pore.yx*(.047+flake*.18);
    }
    if(id==52||id==11){
        rough=.367+.24*pore.y;
        slope+=pore.yz*.172;
    }
#else
    if(stone){
        float2 deck=float2(p.x,1.-p.y);
        float d=abs(frac((deck.y+.64*deck.x+.56)/8.4)-.5);
        float bars=abs(frac((deck.x+.15*deck.y)/4.8)-.5);
        float sun=(1.-smoothstep(.31,.435,d))*(1.-.63*smoothstep(.417,.488,bars));
        sun*=(1.-smoothstep(8.,14.,deck.x))*saturate(.846+.39*aging.y);
        c*=float3(.205,.258,.331)+sun*float3(.553,.41,.272);
        m*=.898+.132*frac(51.28*frac(dot(floor(deck/1.2),float2(.437,.55))));
        // Contact in the joins between independently instanced beds and paving.
        float4 ydist=abs(deck.y-float4(-17.54,-5.94,5.86,18.1));
        float nearTrunk=min(min(ydist.x,ydist.y),min(ydist.z,ydist.w));
        float basin=length(max(0.,abs(float2(deck.x-10.031,nearTrunk))-float2(.85,1.78)));
        float trim=abs(abs(deck.x-6.9)-1.14);
        m*=.59+.41*smoothstep(.0,.712,basin);
        m*=.79+.21*smoothstep(.041,.333,trim);
    }
    if(id==32||id==5||id==47)m*=.91;
    if(id==0||id==43||id==28)m*=.87;
    if(id==61){c=float3(.064,.041,.022);m*=.91+.27*aging.r+1.04*pattern;rough=.91;}
    if(id==27)c*=float3(.79,.751,.72);
    if(id==52||id==11)rough=.395;
#if CANOPY
    if(leaf)c*=float3(.677,.72,.68);
    if(id==63||id==46) {
        float throat=pow(1.-panel.y,2.4);
        c*=lerp(float3(.822,.756,.666),float3(.612,.342,.249),throat);
        rough=.591;
    }
    if(id==58)c*=float3(.97,.46,.72);
    if(id==27)c*=.713;
#endif
    if(id==11)c*=float3(.939,.437,.17);
    if(id==52)c*=float3(.87,.65,.48);
    if(id==30||id==23)c*=float3(.76,.642,.548);
#endif
    float3 base=max(.002,c*m*saturate(Tint.r));
#if CANOPY
    Through=base*(leaf?.374:(id==63||id==46||id==58?.241:0.));
#endif
    float strength=(id==18||id==45?2.64:(id==19?1.37:fan?.205:leaf?.235:.099));
    ReliefNormal=normalize(float3(clamp(slope,-.78,.78),1.));
    Microsurface=clamp(rough+.144*aging.g+.261*pattern,.117,.97);
    Metalness=metal?.61:0.;
#if TIDEPORT
    strength=leaf?.128:(id==45?1.74:(id==19?1.04:(id==12?.65:strength)));
#endif
    Radiance=base*strength;
    return base;
"""

water="""
    float2 p=float2(UV.x,1.-UV.y);
    float t=Seconds;
    float shore=saturate((1.084-abs(p.x-6.90))/.27);
    float3 v=normalize(ViewRay);
    float2 s=p*float2(.787,.549)+float2(.034,-.091)*t;
    float4 a=Texture2DSample(Relief,ReliefSampler,s);
    float4 b=Texture2DSample(Relief,ReliefSampler,p.yx*.231+float2(.053,.021)*t);
    float f1=dot(p,float2(4.3,9.23))+.81*sin(p.y*4.6+t*.84)-t*1.97;
    float f2=dot(p,float2(17.2,-28.1))+.95*cos(f1*.43+p.x*4.)+2.447*t;
    float f3=dot(p,float2(31.5,37.4))+.58*cos(f2*.37)+3.611*t;
    float attenuation=1.-smoothstep(.016,.096,fwidth(p.y));
    float2 slope=.0067*cos(f1)*float2(.7,1.)+.0038*sin(f2)*float2(.6,-1.);
    slope+=.0024*cos(f3)*float2(1.,.87)*attenuation+.004*(a.rg+b.gb-1.);
    float3 normal=normalize(float3(slope*(.39+.61*shore),1.));
    float3 ray=reflect(-v,normal);
    float front=dot(ray,Forward.xyz);
    float2 uv=.5+float2(dot(ray,Across.xyz),dot(ray,Vertical.xyz))/max(front,.035);
    float safe=smoothstep(.19,.32,front)*(1.-smoothstep(.443,.498,max(abs(uv.x-.5),abs(uv.y-.5))));
    float4 scene=Texture2DSampleLevel(Mirror,MirrorSampler,clamp(uv,.003,.997),0);
    // Show-only capture leaves clear pixels at the pressure windows. Blend the
    // blue planet fill into those holes and near the limits of the capture.
    float3 sky=lerp(float3(.052,.106,.124),float3(.72,.819,.855),saturate(ray.z*.69+.235-ray.x*.23));
    float hasImage=smoothstep(.1,.32,dot(Forward.xyz,Forward.xyz));
    float3 reflectance=lerp(sky,min(scene.rgb,5.),safe*hasImage*saturate(1.-scene.a));
    float caustic=pow(saturate(.6+.34*cos(f1*.75+.87*sin(f2))+.22*sin(f2*.59)),5.);
    float3 floorTint=lerp(float3(.022,.051,.049),float3(.069,.097,.074),a.g)*(.584+.51*b.g+.36*caustic);
    float nearRail=min(abs(p.y),abs(abs(p.y)-21.));
    float bridgeShade=.39+.61*smoothstep(1.03,2.61,nearRail);
    float fresnel=.059+.941*pow(1.-saturate(dot(normal,v)),4.17);
    float3 rgb=lerp(floorTint*bridgeShade,reflectance*(.67+.17*bridgeShade),.192+.806*fresnel);
    return rgb*(.53+.47*shore);
"""


def pool_shader(still):
    # Preserving the common view transform is important when the wheel turns.
    # Only the flow field, absorption, bottom colour and Fresnel response differ.
    shared=water[water.index("    float3 v="):water.index("    float caustic=")]
    # The uncaptured part of the view through the windows changes from
    # midnight to cloud deck as the wheel rotates under the stationary hub.
    shared=shared[:shared.index("    float3 sky=")]+"""
    float edge=dot(ray,Planet.xyz)-1.;
    float3 sky=lerp(float3(.004,.007,.014),float3(.106,.284,.46),smoothstep(-.013,.04,edge));
    sky+=float3(.108,.228,.336)*exp(-abs(edge)*72.);
    """+shared[shared.index("    float hasImage="):]
    return """
    float2 p=float2(UV.x,1.-UV.y);
    float t=Seconds;
    float shore=1.;
    """+shared.replace("slope*(.39+.61*shore)","slope*"+(".064" if still else "1.39"))+("""
    float3 bottom=float3(.022,.026,.049)*(.51+a.g);
    float facing=pow(1.-saturate(dot(normal,v)),2.78);
    return lerp(bottom,reflectance*float3(.85,.76,.88),.49+.51*facing);
    """ if still else """
    float d=distance(p,float2(11.5,-8.83))-2.78;
    float bubble=(1.-smoothstep(.015,.345,abs(d+.137*(a.r-.5))))*saturate(.23+1.24*b.r);
    float caustic=pow(saturate(.52+.29*cos(f1*.75+.87*sin(f2))+.25*sin(f2*.59)),5.);
    float3 bottom=float3(.038,.274,.254)*(.49+a.g+.62*caustic+.09*sin(d*29.-t*6.8));
    float fresnel=pow(1.-saturate(dot(normal,v)),3.2);
    return lerp(lerp(bottom,reflectance,.21+.70*fresnel),float3(.84,.96,.91),bubble);
    """)


spill="""
    float2 p=float2(UV.x,1.-UV.y);
    float2 flow=float2(p.x,p.y-Seconds*1.71);
    float4 a=Texture2DSample(Relief,ReliefSampler,flow*float2(1.67,.229));
    float4 b=Texture2DSample(Relief,ReliefSampler,flow*float2(3.17,.442)+float2(.03,Seconds*.084));
    float threads=saturate(1.41*a.g+b.b-.55);
    float mist=smoothstep(.71,.97,p.y)*(.34+b.r);
    return lerp(float3(.038,.152,.178),float3(.74,.91,.92),saturate(threads*threads+mist));
"""


def build(assets,lib,folder,source,pools=False,tideport=False):
    import hashlib
    ed=u.MaterialEditingLibrary
    prop=u.MaterialProperty
    def mask(tile):
        src=source/(tile+".tga")
        sig=hashlib.sha256(src.read_bytes()).hexdigest()
        tex=u.load_asset(folder+"/"+tile) if lib.does_asset_exist(folder+"/"+tile) else None
        if not tex or lib.get_metadata_tag(tex,"GinkgoField")!=sig:
            task=u.AssetImportTask()
            task.filename=str(src)
            task.destination_path=folder
            task.automated=task.replace_existing=True
            assets.import_asset_tasks([task])
            tex=u.load_asset(folder+"/"+tile)
            assert tex
            tex.set_editor_property("srgb",False)
            tex.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_MASKS)
            lib.set_metadata_tag(tex,"GinkgoField",sig)
            assert lib.save_loaded_asset(tex,False)
        return tex

    tex=mask("T_GinkgoRelief")
    sky=mask("T_TideportSky") if tideport else None

    def make(name,is_water,program=None):
        path=folder+"/"+name
        if lib.does_asset_exist(path):
            m=u.load_asset(path)
            ed.delete_all_material_expressions(m)
        else:
            m=assets.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
        def node(t,x,y,**kwargs):
            expr=ed.create_material_expression(m,t,x,y)
            for k,v in kwargs.items():expr.set_editor_property(k,v)
            return expr
        def link(expr,target,pin):
            assert ed.connect_material_expressions(expr,"",target,pin)
        uv=node(u.MaterialExpressionTextureCoordinate,-987,-272,coordinate_index=1)
        height=node(u.MaterialExpressionTextureObject,-987,-144,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        if name=="M_TideportDew":
            # Clear glass, with a narrow fogged band at the seals. A local UV pattern
            # follows each panel as the station rotates instead of sliding across it.
            m.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
            m.set_editor_property("translucency_lighting_mode",u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
            sources=dict(GlassUV=node(u.MaterialExpressionTextureCoordinate,-986,-420),
                         Rim=node(u.MaterialExpressionFresnel,-986,158),Relief=height)
            outputs=[("Humidity",1,prop.MP_OPACITY),("Polish",1,prop.MP_ROUGHNESS),
                     ("Mist",3,prop.MP_EMISSIVE_COLOR)]
            program="""
                float2 p=GlassUV;
                float4 f=Texture2DSample(Relief,ReliefSampler,p*float2(.34,2.1));
                float2 edge=min(p,1.-p);
                float seal=1.-smoothstep(.0,.081,min(edge.x,edge.y*5.));
                float2 q=p*float2(12.,87.);
                float2 cell=floor(q);
                float k=frac(sin(dot(cell,float2(71.14,148.53)))*3371.53);
                float2 d=frac(q)-.5+.48*(frac(float2(13.71,75.22)*k)-.5);
                float lens=1.-smoothstep(.026,.13,length(d));
                lens*=smoothstep(.81,.976,k)*saturate(1.-length(fwidth(q))*.69);
                float wet=saturate(.6*seal+f.b*.44+f.r*.22-.218);
                Humidity=saturate(.104+.39*Rim+.193*wet+.205*lens);
                Polish=.052+.149*wet+.108*f.a;
                Mist=float3(.019,.06,.072)*(.23+wet+Rim+.82*lens);
                return float3(.119,.253,.277)*(.856+.214*f.r);
            """
        elif is_water:
            ray=node(u.MaterialExpressionCameraVectorWS,-1220,52)
            obj=node(u.MaterialExpressionTransform,-987,52,transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                transform_type=u.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
            link(ray,obj,"")
            clock=node(u.MaterialExpressionTime,-987,184)
            mirror=node(u.MaterialExpressionTextureObjectParameter,-987,279,parameter_name="StreetMirror",texture=u.load_asset("/Engine/EngineResources/Black"))
            sources=dict(UV=uv,ViewRay=obj,Seconds=clock,Relief=height,Mirror=mirror)
            for i,label in enumerate(("Forward","Across","Vertical")):
                sources[label]=node(u.MaterialExpressionVectorParameter,-987,507+171*i,parameter_name="Mirror"+label,default_value=u.LinearColor(0,0,0,0))
            if pools and name!="M_Spill":
                sources["Planet"]=node(u.MaterialExpressionVectorParameter,-987,1012,parameter_name="MirrorPlanet",default_value=u.LinearColor(0,0,-1,1))
            outputs=[]
            m.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
        else:
            st=node(u.MaterialExpressionTextureCoordinate,-987,-404)
            ao=node(u.MaterialExpressionVertexColor,-987,119)
            sources=dict(ST=st,Metres=uv,Tint=ao,Relief=height)
            outputs=[("Microsurface",1,prop.MP_ROUGHNESS),("Metalness",1,prop.MP_METALLIC),
                     ("ReliefNormal",3,prop.MP_NORMAL),("Radiance",3,prop.MP_EMISSIVE_COLOR)]
            foliage=name=="M_TideportLeaves"
            if tideport and not foliage:
                sources["SkyMap"]=node(u.MaterialExpressionTextureObject,-987,364,texture=sky,
                                       sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
                sources["Lightwell"]=node(u.MaterialExpressionScalarParameter,-987,572,parameter_name="Lightwell",default_value=0.)
            if foliage:
                m.set_editor_property("shading_model",u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
                outputs.append(("Through",3,prop.MP_SUBSURFACE_COLOR))
            program=f"#define TIDEPORT {int(tideport)}\n#define CANOPY {int(foliage)}\n"+paint+"\n#undef CANOPY\n#undef TIDEPORT\n"
            ed.set_material_usage(m,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        pins=[]
        for label in sources:
            pin=u.CustomInput()
            pin.set_editor_property("input_name",label)
            pins.append(pin)
        extra=[]
        for label,n,_ in outputs:
            pin=u.CustomOutput()
            pin.set_editor_property("output_name",label)
            pin.set_editor_property("output_type",getattr(u.CustomMaterialOutputType,"CMOT_FLOAT"+str(n)))
            extra.append(pin)
        surf=node(u.MaterialExpressionCustom,-447,0,inputs=pins,additional_outputs=extra,code=program or (water if is_water else paint),
                  output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for k,v in sources.items():link(v,surf,k)
        for pin,_,slot in outputs:assert ed.connect_material_property(surf,pin,slot)
        assert ed.connect_material_property(surf,"",prop.MP_EMISSIVE_COLOR if is_water else prop.MP_BASE_COLOR)
        m.set_editor_property("two_sided",True)
        ed.recompile_material(m)
        assert lib.save_loaded_asset(m,False)
        return m
    if pools:
        return {key:make("M_"+key,True,code) for key,code in
                (("TidalSheet",pool_shader(False)),("StillSheet",pool_shader(True)),("Spill",spill))}
    if tideport:
        make("M_TideportDew",False)
        return make("M_Tideport",False),make("M_TideportLeaves",False)
    return make("M_Ginkgo",False),make("M_Watercourse",True)
