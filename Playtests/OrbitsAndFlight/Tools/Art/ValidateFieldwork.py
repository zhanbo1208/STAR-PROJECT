"""Validate a read-only acquisition. Emit only into the named diagnostics folder."""
from FieldworkReview import DATA,rows,emit,settings,film,sha,quantile
from collections import defaultdict,Counter
from pathlib import Path
import sys,subprocess,math
import numpy as np
from PIL import Image

def by_view(path):
    table=defaultdict(list)
    for record in rows(path/'poses.csv'):
        table[record['view']].append(record)
    return table

def validate(variant,dest):
    dest.mkdir(parents=True,exist_ok=True)
    p=DATA/variant
    f,t=p/'Film',p/'Time'
    film(f,dest)
    a,b=settings(f),settings(t)
    assert a.pop('mode')=='Film' and b.pop('mode')=='Time' and a==b
    assert a['gpu'] and a['rhi']=='D3D12' and a['size']=='1920x1080' and float(a['screen_pcnt'])==100
    # Compare binding paths, including each installed override and collision shell.
    def bindings(path):
        return Counter(tuple(r.values())[1:] for r in rows(path/'bindings.csv'))
    x,y=bindings(f),bindings(t)
    assert x==y,(list((x-y).items())[:3],list((y-x).items())[:3])
    assert any(k[:3]==('ArticulatedFuselage','1','0') and k[3].endswith('/CrewFuselage.CrewFuselage') for k in x)
    assert any(k[:3]==('Exterior','0','1') for k in x)
    films,times=by_view(f),by_view(t)
    assert set(films)==set(times) and len(films)==81
    assert len(set(k[:2] for k in films))==18
    samples=defaultdict(list)
    for record in rows(t/'frames.csv'):
        samples[record['view'],record['phase']].append(record)
    assert set(u for u,v in samples)==set(times)
    mips=defaultdict(dict)
    for path in (f,t):
        for r in rows(path/'mips.csv'):
            assert 0<=int(r['resident'])<=int(r['total'])
            mips[path.name,r['view']][r['texture'],r['t']]=int(r['resident']),int(r['total'])
    print('Bindings',sum(x.values()),'captures',len(films),flush=True)
    output=[]
    for name,movie in sorted(films.items()):
        sampled=times[name]
        data=samples[name,'move']
        assert len(samples[name,'cut'])==48 and len(sampled)==len(data)==145,name
        assert min(float(r['ms']) for r in data)>0 and min(float(r['vram_mib']) for r in data)>0
        assert [int(r['frame']) for r in data]==list(range(len(data)))
        max_pos=max_deg=max_fov=max_env=0.
        sync=0
        # Compare only coincident normalised instants, without interpolating movement.
        for i,r in enumerate(movie):
            assert r['view']==name and abs(i/(len(movie)-1)-float(r['t']))<1e-6
            j,rem=divmod(i*(len(sampled)-1),len(movie)-1)
            if rem:continue
            z=sampled[j]
            assert z['t']==r['t'] and r['route']==z['route']==str(int(name[:2]))
            sync+=1
            def delta(k):
                return abs(float(z[k])-float(r[k]))
            max_pos=max(max_pos,math.sqrt(sum(delta('world_'+k+'_cm')**2 for k in 'xyz')))
            max_deg=max(max_deg,*(min(delta(k),abs(360.-delta(k))) for k in ('pitch','yaw','roll')))
            max_fov=max(max_fov,delta('hfov'))
            max_env=max(max_env,*(delta(k) for k in ('epoch_s','planet','sun_x','sun_y','sun_z','visible_sun','key','sky','bounce','ev_bias','white_k','bloom','pressure_pa','air_k','dust_depth','wind_x','wind_y','wind_z')))
        assert sync>=3
        l,m=mips['Film',name],mips['Time',name]
        # The original even-length shots sample residency on frame 47/48.
        # Keep those actual times and compare residency only at common instants.
        shared=l.keys() & m.keys()
        assert len(l)==len(m)==24 and len(shared)>=16 and all(l[k][1]==m[k][1] for k in shared)
        image=Image.open(f/(name+'.jpg'))
        assert image.size==(1920,1080)
        # Compare decoded middle frame and photograph at a quarter linear resolution
        # to avoid scoring codec chroma subsampling as a different camera.
        photo=np.asarray(image.convert('RGB').resize((480,270),Image.Resampling.BOX),dtype=np.float32)
        image.close()
        video=subprocess.check_output(['ffmpeg','-v','error','-xerror','-threads','3','-i',str(f/(name+'.mp4')),
              '-vf',r'select=eq(n\,%d),scale=480:270:flags=area'%(len(movie)//2),
              '-f','rawvideo','-pix_fmt','rgb24','pipe:1'])
        decoded=np.frombuffer(video,dtype=np.uint8).reshape(photo.shape)
        diff=photo-decoded
        rmse=float(np.mean(diff**2)**.5)
        output.append([name,len(movie),sync,round(max_pos,5),max_deg,max_fov,round(max_env,6),
                       len(shared),sum(l[k][0]!=m[k][0] for k in shared),round(rmse,3),round(float(np.mean(np.abs(diff))),3),
                       round(float(photo.std()),3),max(float(r['vram_mib']) for r in data)])
    emit(dest/'check.csv',('view','film_n','shared_times','position_cm','angle_deg','fov_deg','weather_light_max_abs','mips_n','residency_delta_n','midframe_rmse','midframe_mae','image_std','local_vram_peak_mib'),output)
    print('max',list(np.max(np.array([row[1:] for row in output],dtype=float),axis=0)))
    print('inspect',[r for r in output if r[3]>.1 or r[4]>.01 or r[5]>.01 or r[6]>.001 or r[9]>5. or r[11]<3.][:8])
if __name__=='__main__':
    validate(sys.argv[1],DATA/sys.argv[2])
