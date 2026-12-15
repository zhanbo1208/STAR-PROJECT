"""Audit the paced Windows round trip and its selected real-time takes.

ffmpeg only supplies small in-memory luminance samples. The archived video
remains the game's original 1920 x 1080 capture. The two explicit flight
fixture changes, gaps in the film and hardware measurements are kept apart.
"""
import argparse
import csv
from itertools import groupby
import json
from pathlib import Path
import subprocess
import numpy as np

def read(path):
    with path.open(encoding='utf-8-sig',newline='') as f:
        return [{k:float(v) if k!='leg' else v for k,v in row.items()} for row in csv.DictReader(f)]

def data(rows,*columns):
    return np.array([[row[c] for c in columns] for row in rows])

def audit(folder):
    trace=read(folder/'drive.csv')
    film=read(folder/'frames.csv')
    report={'samples':len(trace),'frames':len(film)}
    events=list(key for key,g in groupby(trace,key=lambda r:r['leg']))
    assert events==('boarding pilot orbit approach touchdown downstairs walktoport platform express exittrain civic '
                    'assay return platform express exittrain hangar parked').split(),events
    assert all(v['frame']==i for i,v in enumerate(film))
    captures=folder/'Crossing.mp4'
    info=json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0',
        '-show_entries','stream=width,height,nb_frames,avg_frame_rate,codec_name,duration','-of','json',str(captures)]))
    stream=report['video']=info['streams'][0]
    assert (stream['width'],stream['height'],stream['avg_frame_rate'])==(1920,1080,'24/1')
    assert int(stream['nb_frames'])==len(film)
    assert np.isfinite(data(trace,*[k for k in trace[0] if k!='leg'])).all()
    assert np.isfinite(data(film,*[k for k in film[0] if k!='leg'])).all()
    dt=np.diff(data(trace,'sim_s').ravel())
    assert dt.min()>0 and dt.max()<.92,(dt.min(),dt.max())
    report['elapsed_s']=trace[-1]['sim_s']-trace[0]['sim_s']
    report['express']=[]
    for direction in (0,1):
        ride=[row for row in trace if row['origin']==direction and row['leg']=='express']
        trip=data(ride,'sim_s','trip','port_x','ride')
        duration=trip[-1,0]-trip[0,0]
        assert 358.<duration<=360.1,duration
        assert np.max(np.abs(np.diff(trip[:,0])-np.diff(trip[:,1])*360.))<.005
        assert np.all(trip[:,3]) and np.all(np.diff(trip[:,1])>0)
        distance=(trip[-1,2]-trip[0,2])*(1-2*direction)
        assert 14880.<distance<14975.
        report['express'].append(dict(origin=direction,samples=len(ride),elapsed_s=round(duration,3),
            port_axis_displacement_m=round(distance,2),max_sample_gap_s=round(float(np.max(np.diff(trip[:,0]))),4)))
    assert any(x['desk'] for x in trace if x['leg']=='assay')
    assert all(x['ride']==0 for x in trace if x['leg'] in ('parked','boarding','assay'))
    assert any(x['gear']<.01 for x in trace if x['leg']=='approach')
    assert all(x['gear']>.99 for x in trace if x['leg']=='downstairs')
    assert any(x['stair']>.99 and x['hatch']>.99 for x in trace if x['leg']=='downstairs')
    assert max(x['port_x'] for x in trace if x['leg']=='approach')>18000.
    report['desk_samples']=sum(1 for x in trace if x['leg']=='assay' and x['desk'])
    report['parked_port_m']=data([trace[-1]],'port_x','port_y','port_z')[0].tolist()
    report['legs']=events
    # A shot ends on a phase change, a scripted sample gap, or a cut between
    # flight fixtures. Suppress intentional cuts when ranking abrupt changes.
    starts=[0]+[i for i in range(1,len(film)) if film[i]['leg']!=film[i-1]['leg'] or
                film[i]['sim_s']-film[i-1]['sim_s']>.063]+[len(film)]
    assert all(r['sim_s']>p['sim_s'] for p,r in zip(film,film[1:]))
    report['takes']=[]
    with subprocess.Popen(['ffmpeg','-v','error','-nostdin','-threads','2','-i',str(captures),
            '-an','-filter_threads','1','-vf','scale=256:144:flags=area','-pix_fmt','gray','-f','rawvideo','pipe:1'],
            stdout=subprocess.PIPE) as pipe:
        for start,end in zip(starts,starts[1:]):
            y=[]; delta=[]; flat=[]; prev=None
            for i in range(start,end):
                frame=np.frombuffer(pipe.stdout.read(256*144),dtype=np.uint8).astype('f')
                assert frame.size==256*144
                y.append(frame.mean())
                if frame.std()<4.:flat.append(i)
                delta.append(abs(frame-prev).mean() if prev is not None else 0.)
                prev=frame
            item=film[start]
            report['takes'].append(dict(leg=item['leg'],origin=int(item['origin']),start=start,end=end-1,
                    time_s=round(start/24,3),sim_s=item['sim_s'],count=end-start,luma_min=round(float(min(y)),2),
                    luma_max=round(float(max(y)),2),peak_delta=round(float(max(delta)),2),
                    at=start+int(np.argmax(delta)),flat=flat))
        assert not pipe.stdout.read(1)
        assert pipe.wait()==0
    (folder/'Journey.json').write_text(json.dumps(report,indent=1)+'\n',encoding='utf8')
    print('elapsed',round(report['elapsed_s'],2),'frames',len(film),'takes',len(report['takes']),
          'desk',report['desk_samples'],'flat',sum(len(t['flat']) for t in report['takes']))
    print(report['express'])
    for shot in sorted(report['takes'],key=lambda x:x['peak_delta'],reverse=True)[:7]:
        print(shot['leg'],shot['origin'],shot['at'],shot['peak_delta'],shot['luma_min'],shot['luma_max'])
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('evidence',type=Path,nargs='?',
            default=Path(__file__).resolve().parents[2]/'Build/Fieldwork/Evidence/After/Journey')
    audit(parser.parse_args().evidence)
