"""Cross-reference the original checklist with saved meshes and live slot overrides.

Usage: python -B Tools/Art/FieldworkLedger.py Before
       python -B Tools/Art/FieldworkLedger.py After
"""
import argparse
import hashlib
from collections import defaultdict
from pathlib import Path
import re
from FieldworkReview import ROOT, OUT, DATA, rows, emit

def distinct(values,split=' | '):
    return split.join(dict.fromkeys(x for x in values if x))

def import_record(package):
    # UE resolves an FBX relative to the package. A staged project may have
    # no ArtSource link, in which case the editor will expose only a basename.
    p=ROOT/(package.replace('/Game/','Content/')+'.uasset')
    if not p.is_file():return None,''
    reg=rb'"RelativeFilename"\s*:\s*"([^"]+\.fbx)".{0,180}?"FileMD5"\s*:\s*"([a-f0-9A-F]{32})"'
    hit=re.search(reg,p.read_bytes())
    if not hit:return None,''
    target=(p.parent/hit[1].decode('utf-8')).resolve()
    return (target.relative_to(ROOT) if target.is_relative_to(ROOT) else None),hit[2].decode().lower()

def get_sources(package,model,installed):
    key=package.rsplit('/',1)[1]
    candidates=[Path(p) for p in model.get('同名源文件候选','').split(' | ') if p and (ROOT/p).is_file()]
    origin=installed.get('origin')
    if origin and '/' in origin and (ROOT/origin).is_file():candidates.insert(0,Path(origin))
    # Some recorded paths predate the integrated coach and quarry.
    if key in ('MeridianExpress','QuarryBasalt'):
        candidates.insert(0,Path('ArtSource/FieldService')/(key+'.fbx'))
    imported,digest=import_record(package)
    if imported and (ROOT/imported).is_file():candidates.insert(0,imported)
    if not candidates:
        candidates=[p.relative_to(ROOT) for p in (ROOT/'ArtSource').rglob(key+'.fbx')]
    source=next((p for p in candidates if p.suffix.lower()=='.fbx' and (ROOT/p).is_file()),None)
    if not source:return '',distinct(str(p) for p in candidates),digest,''
    folder=source.parent
    suggested=[source.with_suffix('.blend')]
    scenes=sorted((ROOT/folder).glob('*.blend'))
    if len(scenes)==1:suggested.append(folder/scenes[0].name)
    if folder==Path('ArtSource/Architecture'):
        suggested.append(folder/('Apron.blend' if key in ('MeridianPortTower','PortLoadingBridge') else 'CivilArchitecture.blend'))
    if 'FieldService/Outposts' in folder.as_posix():suggested.append(Path('ArtSource/FieldService/BuildOutposts.py'))
    if 'FlightMechanisms' in folder.as_posix():suggested.append(folder/'ExportFlightRig.py')
    if 'Landforms' in folder.as_posix():suggested.append(Path('Tools/CreateRockMeshes.py'))
    if 'FieldPersonnel' in folder.as_posix():suggested.append(Path('ArtSource/FieldPersonnel/BuildFieldPersonnel.py'))
    if 'Workshop' in folder.as_posix():suggested.append(Path('ArtSource/Workshop/PrepareMeshes.py'))
    if key=='CrewFuselage':suggested.extend([Path('ArtSource/SurveyCraft/PressureShell.py'),folder/'BuildCabin.py'])
    if 'FieldService/Instruments' in folder.as_posix():suggested.append(Path('ArtSource/FieldService/BuildInstruments.py'))
    if 'Workshop/Prepared' in folder.as_posix():
        native=ROOT/'ArtSource/Workshop'/key
        suggested.extend(p.relative_to(ROOT) for p in native.glob('*.blend'))
    current=hashlib.md5((ROOT/source).read_bytes()).hexdigest()
    return source.as_posix(),distinct(p.as_posix() for p in suggested if (ROOT/p).is_file()),digest,current

def actorname(txt):
    return re.sub(r'_\d+$','',txt)
def sheet(path,records):
    keys=list(dict.fromkeys(key for r in records for key in r))
    emit(path,keys,([r.get(field,'') for field in keys] for r in records))

def report(stage):
    tasks=rows(OUT/'Tasks.csv')
    assets=rows(OUT/'Assets.csv')
    routes=rows(OUT/'Routes.csv')
    assert len(assets)==len({r['number'] for r in assets})==176
    assert len(tasks)==len({r['id'] for r in tasks})==123
    assert len(routes)==len({r['route'] for r in routes})==18
    catalog={r['UE 资源路径']:r for r in rows(ROOT/'Docs/Art/Models.csv')}
    target=DATA/stage
    registered={r['package']:r for r in rows(target/'meshes.csv')}
    bypackage=defaultdict(list)
    bound=rows(target/'Film/bindings.csv')
    recovered=set()
    if stage=='Before':
        for key in ('FleetBindings','OtherBindings'):
            path=DATA/'Recovery'/(key+'.csv')
            if not path.is_file():continue
            supplemental=rows(path)
            if key=='OtherBindings':recovered.update(r['mesh'].split('.')[0] for r in supplemental)
            bound.extend(supplemental)
    for record in bound:
        bypackage[record['mesh'].split('.')[0]].append(record)
    shown=0
    for a in assets:
        number=a['number']
        key=a['package']
        if number in ('80','81'):
            a['scope']='保留原表空白，范围外'
            continue
        related=[t for t in tasks if number in t['asset_numbers'].split()]
        model=catalog.get(key,{})
        saved=registered.get(key,{})
        a['tasks']=distinct((t['id'] for t in related),' ')
        a['routes']=' '.join(sorted({r for t in related for r in t['routes'].split()}))
        a['file']=key.replace('/Game/','Content/')+'.uasset'
        a['file_status']='在库' if (ROOT/a['file']).is_file() else '待核对文件'
        a['fbx'],a['editable'],digest,current=get_sources(key,model,saved)
        a[stage.lower()+'_import_md5']=digest
        a[stage.lower()+'_file_md5']=current
        a[stage.lower()+'_source_match']='一致' if current and current==digest else '核对几何和导入历史'
        a['source_index']=model.get('含名称的运行时代码','')
        label=stage.lower()
        matched=bypackage[key]
        shown+=bool(matched)
        a[label+'_mounted']=distinct(actorname(r['actor'])+'.'+actorname(r['component'])+('' if r['visible']=='1' else '（隐藏）') for r in matched)
        a[label+'_override']=distinct(r['name']+' → '+r['effective'].split('.')[-1] for r in matched if r['imported']!=r['effective'])
        a[label+'_lod']=saved.get('triangles','')
        a[label+'_collision']=saved.get('collision_hulls','')
        a[label+'_slots']=distinct(r['name']+'='+r['effective'].split('.')[-1] for r in matched)
        a[label+'_readback']='已记录组件' if matched else '本组未采到组件'
        a['evidence']='Evidence/'+stage+'/Film/bindings.csv' if matched else ''
        if stage=='Before' and key.startswith('/Game/Survey/Fleet/') and matched:a['evidence']='Evidence/Recovery/FleetBindings.csv'
        if key in recovered:
            a['evidence']='Evidence/Recovery/OtherBindings.csv'
            a['before_readback']='修改该资产前补采，FBX 和包哈希与开工记录一致'
        if stage=='Before':a['before_source']=a['evidence']
        if number in ('136','146','147','148','149'):
            a['scope']='保留旧件。当前装配用 '+{'136':'60 CrewFuselage','146':'CrewStairFoot','147':'CrewStairHead','148':'CrewInterior','149':'60 CrewFuselage'}[number]
        elif stage=='Before' and not a.get('scope'):a['scope']='原组件'
    for r in routes:
        number=r['route'].zfill(2)
        relevant=[t for t in tasks if number in t['routes'].split()]
        r['all_tasks']=distinct((t['id'] for t in relevant),' ')
        r['assets']=distinct((a['number'] for a in assets if number in a.get('routes','').split()),' ')
        r['shots']=distinct((p.stem for p in sorted((target/'Film').glob(number+'-*.mp4'))),' ')
        for label in (['Before','After'] if stage=='After' else ['Before']):
            times=next(x for x in rows(DATA/label/'Time/times.csv') if x['route']==number)
            for field in ('samples','median_ms','p95_ms','p99_ms','vram_peak_mib','cut_max_ms','cut_vram_peak_mib','max_pending'):
                r[label.lower()+'_'+field]=times[field]
            r[label.lower()+'_evidence']='Evidence/'+label+'/Film/'+number+'-*'
        r['poses']='Film/poses.csv'
        r['settings']='Time/settings.txt'
    sheet(OUT/'Assets.csv',assets)
    sheet(OUT/'Routes.csv',routes)
    print(stage,'bindings',shown,'catalogued',len(assets),'editable',sum(bool(r.get('editable')) for r in assets))
    print('No matching source FBX:',[r['number'] for r in assets if r['package'] and not r.get('fbx')])
    print('Not in capture:',[r['number'] for r in assets if r['package'] and not r.get(stage.lower()+'_mounted')])
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('stage',choices=['Before','After'])
    report(p.parse_args().stage)
