"""Derive depth-only static meshes from the current opaque LOD0 triangles.
Regenerate after modifying a source in the list below. Unchanged FBX files are verified and retained.
"""
from pathlib import Path
import sys,json,runpy,hashlib
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from Workshop import *
out=BASE/'Casts'
out.mkdir(exist_ok=True)
inspector=runpy.run_path(str(ROOT/'Tools/InspectBlenderExports.py'))
measurements=dict(blender=bpy.app.version_string,files={},derivation={})
manifest=dict(root='.',measurements='Measurements.json',destination='/Game/Survey/Fieldwork',
    meshes={},materials={'MillSteel':slots['MillSteel']})

def combine(label,package,registry,skip):
    source=BASE.parent/(package+'.fbx')
    dest=out/(label+'.fbx')
    receipt=out/'Measurements.json'
    digest=hashlib.sha256(source.read_bytes()).hexdigest()
    # UE triangulates the 25 m extrusion differently from Blender's FBX
    # exporter. Retain its production n-gons, bevels and vertex coordinates.
    stock=source.parent/'CivilArchitecture.blend' if label=='GuideOccluder' else None
    stock_id=hashlib.sha256(stock.read_bytes()).hexdigest() if stock else ''
    if receipt.is_file() and dest.is_file():
        previous=json.loads(receipt.read_text())
        old=previous.get('derivation',{}).get(dest.name,{})
        if old.get('source_sha256')==digest and old.get('stock_id','')==stock_id and old.get('transmissive')==sorted(skip) and \
                set(previous['files'][dest.name]['surfaces'][0]['triangles_by_material'])=={'MillSteel'}:
            saved=previous['files'][dest.name]
            assert hashlib.sha256(dest.read_bytes()).hexdigest()==saved['sha256']
            measurements['files'][dest.name]=saved
            measurements['derivation'][dest.name]=old
            manifest['meshes'][dest.name]='none'
            print('Unchanged',dest.name)
            return
    if registry:
        meta=json.loads(source.with_name(registry+'.json').read_text(encoding='utf-8-sig'))[source.stem]
    else:
        data=inspector['inspect_file'](source)
        pieces=data['surfaces']
        meta=dict(triangles=sum(p['triangles'] for p in pieces),
                  materials=sorted({k for p in pieces for k in p['triangles_by_material']}))
        if package.endswith('/ExpressCoachwork'):
            counts=json.loads(source.with_suffix('.json').read_text(encoding='utf-8-sig'))
            assert meta['triangles']==counts['triangles'] and len(pieces)==counts['solids']
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.fbx_import(filepath=str(source))
    static=[o for o in bpy.context.scene.objects if o.type=='MESH' and not o.name.startswith('UCX_')]
    o=max(static,key=lambda v:len(v.data.loop_triangles))
    if len(static)>1:
        bpy.ops.object.select_all(action='DESELECT')
        for part in static:part.select_set(True)
        bpy.context.view_layer.objects.active=o
        bpy.ops.object.join()
        bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    m=o.data
    m.calc_loop_triangles()
    print(source.name,len(static),'pieces',len(m.loop_triangles),'triangles')
    assert len(m.loop_triangles)==meta['triangles'],meta
    assert o.matrix_world.translation.length<.0001
    if stock:
        import numpy as np
        coords=np.array([o.matrix_world@v.co for v in m.vertices])
        bpy.ops.wm.read_factory_settings(use_empty=True)
        with bpy.data.libraries.load(str(stock),link=False) as (saved,copied):
            copied.objects=[source.stem]
        o=copied.objects[0]
        bpy.context.scene.collection.objects.link(o)
        m=o.data
        check=np.array([o.matrix_world@v.co for v in m.vertices])
        assert len(m.loop_triangles)==meta['triangles']
        assert check.shape==coords.shape and np.max(np.abs(check-coords))<.000005
    names=[s.name for s in m.materials]
    assert set(names)==set(meta['materials']),names
    assert skip<=set(names)
    bm=bmesh.new()
    bm.from_mesh(m)
    remove=[f for f in bm.faces if names[f.material_index] in skip]
    assert bool(remove)==bool(skip)
    if remove:bmesh.ops.delete(bm,geom=remove,context='FACES')
    for f in bm.faces:f.material_index=0
    bm.to_mesh(m)
    bm.free()
    m.materials.clear()
    m.materials.append(bpy.data.materials.get('MillSteel') or bpy.data.materials.new('MillSteel'))
    o.name=m.name=label
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active=o
    o.select_set(True)
    while len(m.uv_layers)>1:m.uv_layers.remove(m.uv_layers[-1])
    m.calc_loop_triangles()
    original=[tuple(o.matrix_world@v.co) for v in m.vertices]
    count=len(m.loop_triangles)
    assert count<=meta['triangles'] and count>.8*meta['triangles']
    bpy.ops.export_scene.fbx(filepath=str(dest),axis_forward='-Y',axis_up='Z',use_selection=True,
        apply_unit_scale=True,mesh_smooth_type='FACE',use_triangles=not stock,add_leaf_bones=False,bake_anim=False)
    info=inspector['inspect_file'](dest)
    assert not info['collision']
    assert info['surfaces'][0]['triangles']==count
    assert info['surfaces'][0]['triangles_by_material']=={'MillSteel':count}
    result=inspector['bounds'](original)
    assert all(abs(a-b)<.00001 for k in result for a,b in zip(result[k],info[k]))
    measurements['files'][dest.name]=info
    measurements['derivation'][dest.name]=dict(source=package+'.fbx',
        source_sha256=digest,transmissive=sorted(skip),source_triangles=meta['triangles'])
    if stock:
        measurements['derivation'][dest.name].update(stock_id=stock_id)
    manifest['meshes'][dest.name]='none'
    print('Shadow',label,count,'of',meta['triangles'],'in one opaque section')

for label in ('FreightStand','SurveyStand','LandingApron'):
    combine(label+'Occluder','Fieldwork/Apron/'+label,None,set())
combine('TowerOccluder','Architecture/MeridianPortTower',None,{'EnclosurePane'})
combine('AvenueOccluder','Architecture/MeridianAvenueBay','ArchitectureMeshes',set())
combine('CabinOccluder','CrewCabin/CrewInterior','Components',{'M_Glazing_OpticalClear','M_DeckHud'})
combine('FuselageOccluder','CrewCabin/CrewFuselage','Components',{'M_Glazing_ExteriorSmoked'})
combine('HatchOccluder','CrewCabin/CrewHatch','Components',set())
combine('CollarOccluder','FieldService/PressureCollar',None,set())
combine('UpperStepOccluder','CrewCabin/CrewStairHead','Components',set())
# Each oleo travels independently. Four feet use the same replaceable
# circular sole. Reuse its projection only while the geometry still agrees.
def verify_feet():
    import numpy as np
    files=[BASE.parent/'FlightMechanisms'/(end+side+'Pad.fbx') for end in ('Aft','Nose') for side in ('Port','Starboard')]
    fingerprints={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in files}
    receipt=out/'Measurements.json'
    previous=json.loads(receipt.read_text()).get('soles',{}) if receipt.exists() else {}
    if previous.get('hashes')==fingerprints:
        measurements['soles']=previous
        return
    def points(f):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.wm.fbx_import(filepath=str(f))
        obj,=[o for o in bpy.context.scene.objects if o.type=='MESH' and not o.name.startswith('UCX_')]
        verts=np.array([tuple(obj.matrix_world@v.co) for v in obj.data.vertices])
        obj.data.calc_loop_triangles()
        return verts[np.array([tuple(t.vertices) for t in obj.data.loop_triangles])]
    reference=points(files[0])
    largest=max(float(np.max(np.abs(points(f)-reference))) for f in files[1:])
    print('Soles deviation',largest)
    assert largest<.000015,largest
    measurements['soles']=dict(hashes=fingerprints,max_per_coordinate_m=largest)

verify_feet()
combine('SoleOccluder','FlightMechanisms/AftPortPad','Components',set())
for end in ('Aft','Nose'):
    for side in ('Port','Starboard'):
        for kind in ('Leg','Shoe'):
            item=end+side+kind
            combine(item+'Occluder','FlightMechanisms/'+item,'Components',set())
for item in ('GearWellDoor','StairBayDoor'):
    combine(item+'Occluder','FlightMechanisms/'+item,'Components',set())
for item in ('CrewStairFoot','CrewUpperRail','CrewLowerRail','CrewStick','CrewThrottle','CrewLiftLever'):
    combine(item+'Occluder','CrewCabin/'+item,'Components',set())

combine('CoachOccluder','FieldService/MeridianExpress',None,{'TransitGlazing'})
combine('BodyFrameOccluder','FieldService/ExpressCoachwork',None,set())
combine('ShelterOccluder','WorldKits/ConcourseBay',None,set())
combine('TruckOccluder','WorldKits/ExpressUnderframe',None,set())
combine('WheelOccluder','Fieldwork/RunningGear/ExpressAxle',None,set())
combine('BolsterOccluder','Fieldwork/RunningGear/ExpressBolster',None,set())
combine('RackOccluder','Architecture/CarriageFittings','ArchitectureMeshes',set())
combine('LeafOccluder','Fieldwork/Crossing/SaloonLeaf',None,{'TransitGlazing'})
combine('LightCoveOccluder','Fieldwork/Crossing/VestibuleCeiling',None,set())
combine('DoorTrackOccluder','Fieldwork/Crossing/SaloonTrack',None,set())
combine('StepOccluder','Fieldwork/Crossing/ConcourseSteps',None,set())
combine('SillOccluder','Fieldwork/Crossing/StepLanding',None,set())
combine('EdgeOccluder','Fieldwork/Crossing/PlatformEdge',None,set())
combine('GuideOccluder','Architecture/RailGuideway','ArchitectureMeshes',set())
combine('BerthOccluder','FieldService/Station/StationBerth','geometry',set())
combine('LockOccluder','FieldService/Station/StationLockGallery','geometry',{'PolarisedPane'})
combine('ArchiveBayOccluder','WorldKits/ArchiveBay',None,set())
# Contact shadows on the assay bench must survive the reverse view from
# behind the clerk. Its gauge and reading windows use opaque enamel and a
# polarising cover. Exclude the translucent glazing on the optical bench.
for item in ('AccessionCases','AssayCabinet','AssayLining','BalanceLight','CounterReader',
             'PressureInstrument','ReferenceLocker','SectionSamples','WeighStation'):
    combine(item+'Occluder','Fieldwork/Assay/'+item,None,set())
combine('OpticalOccluder','Architecture/ExchangeOpticalBench','ArchitectureMeshes',{'Glazed'})
for key,v in [('Meshes',manifest),('Measurements',measurements)]:
    (out/(key+'.json')).write_text(json.dumps(v,indent=1,sort_keys=True)+'\n',encoding='utf-8')
