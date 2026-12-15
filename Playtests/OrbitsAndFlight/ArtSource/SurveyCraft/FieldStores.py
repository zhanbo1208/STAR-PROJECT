"""Loaded canvas carriers, rolled hems and roller restraints in the port cradle."""
from math import sin,cos,pi,exp
from mathutils import Vector
import bmesh

CANVAS="M_FieldBag_Canvas"
EDGE="M_Cabin_Quilting"
OXIDE="M_Cockpit_FrameMatte"
STRAP="M_Seat_Fabric"
METAL="M_Metal_Bare"
BRONZE="M_Deck_Burnished"

def build(k,parts):
    add=parts.append
    def tube(label,a,b,r,mat,n=10):
        add(k.tube(label,a,b,r,mat,sides=n))
    def pipe(label,path,r,mat,n=10):
        for a,b in zip(path,path[1:]):
            if (Vector(a)-Vector(b)).length>.0005:tube(label,a,b,r,mat,n)
    def dye(obj,index):
        # Alpha selects the cut of the same canvas bolt. A single material
        # and one grain texture serve both faces and the turnover.
        k._attributes(obj.data,.15)
        colour=obj.data.color_attributes['SurfaceFinish']
        shift=(.111,.453,.75)[index]
        for c in colour.data:c.color=(*c.color[:3],shift)
        for v in obj.data.uv_layers['UVDetail'].uv:
            v.vector=(v.vector.x*1.25+shift,v.vector.y*1.25+.16*index)
        add(obj)
    for index,cx in enumerate((-.126,.688,1.502)):
        w=(.336,.321,.342)[index]
        fullness=(.068,.039,.084)[index]
        fall=(.005,.083,.026)[index]
        skew=(-.022,.031,-.013)[index]
        h=(1.023,1.061,.989)[index]
        x0=cx+(.012,-.038,.043)[index]
        rake=(-.084,.159,-.047)[index]
        def tension(z):return x0+(z-h)*rake
        def settle(x,y,z):
            u=(x-cx)/w
            t=min(1.,max(0.,(z-.611)/.67))
            return Vector((x+skew*t*t,y,z-t*(fall+u*skew*.57+.018*t*(1.-u*u))))
        def front(x,z):
            u=(x-cx)/w;v=(z-.61)/.66
            bulge=max(0.,1.-u*u)*max(0.,sin(pi*v))
            crease=exp(-((v-.126-.072*u)/.188)**2)
            fold=.012*sin(u*13.+index+v*8.)*crease
            dx=x-tension(z)
            # Compressed cloth under the web with fan folds at its edges.
            load=(.012,.019,.024)[index]*exp(-(dx/.058)**2)
            fan=.009*sin(28.*(v-.67)-abs(dx)*31.+index)*exp(-abs(dx)/.14)*exp(-((v-.66)/.235)**2)
            return .821-fullness*bulge+.005*sin(u*9.+v*15.+index)+fold+load+fan
        def row(z,ww,inflate):
            line=[(-1.,.12),(-.965,.60),(-.85,.91)]
            line.extend([(j/12.,1.) for j in range(-9,10)])
            line.extend([(.85,.91),(.965,.60),(1.,.12),(.98,-.78),(.83,-1.),(-.85,-1.),(-.98,-.75)])
            return [settle(cx+u*ww,.92-(.92-front(cx+u*ww,z))*v*inflate,z) for u,v in line]
        bag=[row(z,ww,bulge) for z,ww,bulge in ((.603,w*.84,.69),(.628,w*.98,.91),(.664,w*.995,1.),(.705,w,1.),
               (.753,w*.999,1.),(.794,w,1.),(.866,w*.987,1.),(.915,w,1.),(.96,w,1.),(1.01,w,1.),(1.075,w*.995,1.),
               (1.129,w*.99,1.),(1.19,w*.97,1.),(1.23,w*.96,.99),(1.26,w*.91,.94),(1.286,w*.78,.79))]
        dye(k.loft("Soft specimen carrier",bag,[CANVAS],smooth=56),index)
        # Close the flap over the top seam. The underturn continues into
        # the far side of the carrier. The short front edge is folded twice.
        lip=h+.037
        profiles=[(1.264,w*.76,1.005,0.,.006),(1.296,w*.79,.982,-.006,0.),
                  (1.302,w*.81,.934,-.006,0.),(1.302,w*.834,.858,-.006,0.),
                  (1.289,w*.866,None,-.004,.005),(1.262,w*.921,None,0.,.006),
                  (1.209,w*.943,None,0.,.006),(1.151,w*.925,None,0.,.006),
                  (lip+.031,w*.918,None,0.,.008),(lip,w*.873,None,0.,.010)]
        flap=[]
        for j,(z,ww,y,under,back) in enumerate(profiles):
            line=[]
            for n in range(-9,10):
                u=n/9.;x=cx+u*ww
                zz=z+.011*u*u+.007*u*(index-1)
                yc=y if y is not None else front(x,z)-.011+.014*abs(u)**6
                line.append(settle(x,yc,zz))
            flap.append(line+[p+Vector((0.,back,under)) for p in reversed(line)])
        # Pair the cut edges of the two curved seams one stitch at a
        # time. A single polygon across this folded edge triangulates
        # outside the cloth and produces a zero tangent at the fold.
        n=38
        skin=[(i*n+j,i*n+(j+1)%n,(i+1)*n+(j+1)%n,(i+1)*n+j)
              for i in range(len(flap)-1) for j in range(n)]
        caps=[(base+j,base+j+1,base+36-j,base+37-j)
              for base in (0,n*(len(flap)-1)) for j in range(18)]
        cover=k.mesh("Canvas turnback closure flap",[p for row in flap for p in row],skin+caps,[CANVAS],smooth=51)
        bm=bmesh.new()
        bm.from_mesh(cover.data)
        bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        assert all(e.is_manifold and e.is_contiguous for e in bm.edges)
        bm.to_mesh(cover.data)
        bm.free()
        cover.data.update()
        dye(cover,index)
        # Unroll both faces along the centre warp to keep the grain
        # continuous where the flap rolls over the shoulder of the load.
        run=[0.]
        for a,b in zip(flap,flap[1:]):
            run.append(run[-1]+(b[9]-a[9]).length)
        uv=cover.data.uv_layers["UVDetail"].uv
        for face in cover.data.polygons:
            corners=[divmod(cover.data.loops[j].vertex_index,n) for j in face.loop_indices]
            if len({a for a,b in corners})!=2 or len({min(b,n-1-b) for a,b in corners})!=2:continue
            for j,(a,b) in zip(face.loop_indices,corners):
                uv[j].vector=((min(b,n-1-b)/9.-1.)*w*2.47+.28*index,run[a]*2.47+.065*index)
        pipe("Bound flap hem",flap[-1][:19],.005,EDGE,8)
        for sgn in (-1.,1.):
            pipe("Raised side welt",[r[2 if sgn<0 else 22] for r in bag],.0043,CANVAS,9)
            pipe("Flap taped return",[r[0 if sgn<0 else 18] for r in flap],.0038,EDGE,8)
            for i in range(10):
                z=.666+i*.032
                x=cx+sgn*w*.715
                tube("Carrier seam bar tack",settle(x,front(x,z)-.001,z),
                     settle(x,front(x,z+.017)-.001,z+.017),.0014,EDGE,6)
        # A tilted carry loop emerges through the return on the top seam.
        pipe("Canvas carry loop",[settle(cx+x,y,z) for x,y,z in (
            (-.096,.889,1.271),(-.086,.893,1.317),(-.043,.911,1.342),
            (.042,.911,1.341),(.081,.902,1.331),(.096,.891,1.271))],.009,STRAP,12)
        for sign in (-1.,1.):
            anchor=settle(cx+sign*.093,.893,1.301)
            add(k.box("Handle sewn ground",anchor,(.041,.060,.010),STRAP,.004))
        add(k.box("Carrier cradle base",(cx,.968,.595),(.759,.323,.040),METAL,.013))
        for side in (-1.,1.):
            add(k.box("Folded cradle ear",(cx+side*.365,.871,.685),(.025,.173,.182),METAL,.010))
            add(k.box("Cradle heel block",(cx+side*.317,.845,.634),(.080,.074,.056),OXIDE,.010))
        # A continuous strap wraps the channel under the bag, cams over
        # the buckle roller and returns to the upper back plate.
        rows=[]
        for y,z in ((.887,.587),(.805,.593),(.787,.609)):
            x=tension(.624)
            dy=Vector((0.,.003,-.003))
            a,b=[Vector((x+t,y,z)) for t in (-.027,.027)]
            rows.append([a,b,b+dy,a+dy])
        for z in (.628,.675,.716,.762,.815,.868,.925,h-.025,h,h+.034,lip+.023,1.159,1.224,1.264,1.288):
            x=tension(z)
            contact=.012 if z<h-.025 else .022 if z<h+.025 else .017
            a,b=[settle(xx,front(xx,z)-contact,z+(xx-x)*-rake) for xx in (x-.027,x+.027)]
            d=Vector((0.,.005,0.))
            rows.append([a,b,b+d,a+d])
        for yy,z in ((.834,1.307),(.865,1.314),(.956,1.310),(1.013,1.291),(1.029,1.255)):
            a,b=[settle(x,yy,z) for x in (tension(1.294)-.027,tension(1.294)+.027)]
            d=Vector((0.,-.002,-.005))
            rows.append([a,b,b+d,a+d])
        add(k.loft("Carrier restraining web",rows,[STRAP],smooth=45))
        for j in (0,1):
            pipe("Webbing selvedge",[row[j] for row in rows],.00155,OXIDE,6)
        roller=settle(tension(h),front(tension(h),h)-.020,h)
        def at(dx,dz,depth=0.):return roller+Vector((dx*cos(rake)+dz*sin(rake),depth,dz*cos(rake)-dx*sin(rake)))
        frame=[at(x,z,-.007) for x,z in ((-.037,-.034),(.037,-.034),(.037,.034),(-.037,.034),(-.037,-.034))]
        pipe("Buckle frame",frame,.005,METAL,12)
        tube("Buckle roller",frame[2],frame[3],.008,METAL,16)
        tube("Cam spindle",at(-.04,0.),at(.04,0.),.0065,BRONZE,14)
        piece=k.box("Cam release tang",at(0.,-.001,-.012),(.036,.016,.031),BRONZE,.004)
        piece.rotation_euler.y=rake;add(piece)
        for sign in (-1.,1.):
            x=sign*.036
            tube("Riveted cam cheek",at(x,-.008,-.008),at(x,.010,.003),.007,OXIDE)
            tube("Cam pin cap",at(x,0.,-.005),at(x,0.,-.012),.004,METAL,8)
        # The doubled web runs back down the load side of the catch.
        slack=(.054,.118,.072)[index]
        ribbon=[]
        for i in range(7):
            v=i/6.
            local=h-.031-v*slack
            x=tension(local)+.015*v*v*(1-index)
            y=front(x,local)-.031-.008*sin(v*pi)
            a,b=[settle(x+j,y,local-j*rake) for j in (-.023,.023)]
            ribbon.append([a,b,b+Vector((0.,.004,0.)),a+Vector((0.,.004,0.))])
        add(k.loft("Free web tail",ribbon,[STRAP],smooth=47))
        tube("Folded web stop",ribbon[-1][0],ribbon[-1][1],.0045,OXIDE)
