"""Compare installed vertex and index buffers, independently of source face counts.
Run in the uncooked editor. Coordinates are in centimetres unless stated otherwise.
"""
from pathlib import Path
from collections import Counter
import json, math, os
import unreal as u

def read(name):
    mesh=u.load_asset('/Game/Survey/'+name)
    sections=mesh.get_num_sections(0)
    triangles=[]
    for i in range(sections):
        positions,indices,*_=u.ProceduralMeshLibrary.get_section_from_static_mesh(mesh,0,i)
        points=[(v.x,v.y,v.z) for v in positions]
        triangles.extend(tuple(sorted(points[j] for j in indices[k:k+3])) for k in range(0,len(indices),3))
    config=u.get_editor_subsystem(u.StaticMeshEditorSubsystem).get_lod_build_settings(mesh,0)
    summary={'count':len(triangles),'sections':sections,'reject_degenerates':config.remove_degenerates}
    return summary,triangles

def area(t):
    a,b,c=t
    ux,uy,uz=[x-y for x,y in zip(a,b)]
    vx,vy,vz=[x-y for x,y in zip(c,b)]
    return math.hypot(uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx)*.5

def match(production,depth):
    model,src=read(production)
    shade,dst=read(depth)
    available={}
    for triangle in dst:
        available.setdefault(tuple(round(sum(coord)*.3333333333333333) for coord in zip(*triangle)),[]).append(triangle)
    residual=[]
    max_delta=0.
    import itertools
    for t in src:
        centre=tuple(sum(coord)/3. for coord in zip(*t))
        keys=[tuple(round(x) for x in centre)]
        if any(abs(x-round(x))>.49 for x in centre):
            keys+=list(itertools.product(*({round(x-.01),round(x+.01)} for x in centre)))
        hit=False
        for key in keys:
            pool=available.get(key,[])
            for i,candidate in enumerate(pool):
                if min(math.dist(t[0],p) for p in candidate)>.002: continue
                error=min(max(math.dist(a,b) for a,b in zip(t,rot)) for rot in itertools.permutations(candidate))
                if error<=.002:
                    pool.pop(i)
                    max_delta=max(error,max_delta)
                    hit=True
                    break
            if hit:break
        if not hit:residual.append(t)
    extra=[t for pool in available.values() for t in pool]
    def detail(ts):
        return dict(count=len(ts),cm2=sum(map(area,ts)),examples=sorted(ts,key=area,reverse=True)[:12])
    report=dict(surface=model,projection=shade,max_delta_mm=max_delta*10.,
                absent=detail(residual),extra=detail(extra),total_cm2=sum(map(area,src)))
    u.log(f"Surface {production} {model} {shade} missing {len(residual)} triangles {report['absent']['cm2']:.8f} cm2, extra {len(extra)} {report['extra']['cm2']:.8f} cm2")
    return report

pairs=os.environ.get('FIELDWORK_COMPARE_SHADOW','Architecture/RailGuideway:GuideOccluder,Fieldwork/StepLanding:SillOccluder,Fieldwork/PlatformEdge:EdgeOccluder')
data={k:match(k,'Fieldwork/'+v) for k,v in (part.split(':') for part in pairs.split(','))}
out=Path(os.environ['FIELDWORK_EVIDENCE'])/'After'/'Imports'
(out/('Projected'+os.environ.get('FIELDWORK_COMPARE_NAME','Station')+'.json')).write_text(json.dumps(data,indent=1)+'\n')
