"""Reimport the measured parts of the assembled launch, keeping existing slot paths."""
from pathlib import Path
import json, os, sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from ReimportGeometry import rebuild,root,measure,key,u,lib,ed

def activated(o,spec,cabin):
    # Retain the imported names as the common contract. Some legacy FBXs
    # kept display names and unused slots from a previous splay-leg mesh.
    old=o.get_editor_property('static_materials')
    sections=[[ed.get_lod_material_slot(o,lod,i) for i in range(o.get_num_sections(lod))] for lod in range(o.get_num_lods())]
    active=sorted({i for row in sections for i in row})
    assert active and min(active)>=0 and max(active)<len(old)
    ids=[key(old[i]) for i in active]
    assert sorted(ids)==sorted(spec),(o.get_name(),ids,spec,sections)
    changed=len(old)!=len(active)
    final=[]
    for index,label in zip(active,ids):
        s=old[index]
        if cabin:
            mat=u.load_asset('/Game/Survey/CrewCabin/Finishes/MI_'+label)
            assert mat,label
            if s.material_interface!=mat:
                s.set_editor_property('material_interface',mat)
                changed=True
        if str(s.material_slot_name)!=label:
            s.set_editor_property('material_slot_name',label)
            changed=True
        final.append(s)
    if changed:
        for lod,row in enumerate(sections):
            for section,index in enumerate(row):
                if active.index(index)!=index:ed.set_lod_material_slot(o,active.index(index),lod,section)
        o.set_editor_property('static_materials',final)
        assert lib.save_loaded_asset(o,False)
    new=o.get_editor_property('static_materials')
    for lod,row in enumerate(sections):
        for section,index in enumerate(row):
            actual=ed.get_lod_material_slot(o,lod,section)
            assert key(new[actual])==ids[active.index(index)],(lod,section,actual)
    return [[ids[active.index(index)] for index in row] for row in sections]

names=os.environ.get('STAR_MESH','CrewFuselage').split(',')
finish='/Game/Survey/CrewCabin/Finishes/M_LaunchWingSkin'
output=Path(os.environ['FIELDWORK_EVIDENCE'])/'After'
bounds={}
if os.environ.get('FIELDWORK_MEASURED'):
    bounds=json.loads((output/'Clearances.json').read_text())['centres_and_radii_cm']
    assert all(k in bounds for k in names)
if 'PressureCollar' in names:
    assert bounds.get('PressureCollar')==[87.6,119.8,71.874,63.3,3.4,109.526]
    rebuild('FieldService','Ship/Mechanisms',['PressureCollar'],local_bounds=bounds)
    o=u.load_asset('/Game/Survey/Ship/Mechanisms/PressureCollar')
    s=measure(o)
    s['drawing_cm']=bounds['PressureCollar']
    s['source_file']=o.get_editor_property('asset_import_data').get_first_filename()
    assert s['convex_collision_shapes']==s['simple_collision_shapes']==0
    (output/'Imports'/'PressureCollar.json').write_text(json.dumps(s,indent=1,default=str)+'\n')
    names.remove('PressureCollar')
groups=[]
for folder,dest in [('CrewCabin','CrewCabin'),('FlightMechanisms','Ship/Mechanisms')]:
    spec=json.loads((root/'ArtSource'/folder/'Components.json').read_text())
    groups.append((folder,dest,spec,[k for k in names if k in spec]))
assert sorted(names)==sorted(k for _,_,_,parts in groups for k in parts)
for folder,dest,spec,parts in groups:
    if not parts:continue
    rebuild(folder,dest,parts,source_uvs=2,local_bounds=bounds,shipping_finishes={'M_LaunchWingSkin':finish})
    for name in parts:
        o=u.load_asset('/Game/Survey/'+dest+'/'+name)
        sections=activated(o,spec[name]['materials'],folder=='FlightMechanisms')
        s=measure(o)
        s['sections']=sections
        slots=o.get_editor_property('static_materials')
        assignment={key(k):[str(k.material_slot_name),k.material_interface.get_path_name()] for k in slots}
        assert sorted(assignment)==sorted(spec[name]['materials']),assignment
        assert len(slots)==len(assignment)
        assert len(spec[name]['collision'])==s['convex_collision_shapes']
        if name=='CrewFuselage':
            assert assignment['M_LaunchWingSkin'][1].split('.')[0]==finish,assignment
        s['mesh']=name
        s['authored_pivot_m']=spec[name]['pivot_m']
        s['material_slots']=assignment
        s['source_file']=o.get_editor_property('asset_import_data').get_first_filename()
        s['source_triangles']=spec[name]['triangles']
        s['body_setups']=[str(v) for v in spec[name]['collision']]
        if name in bounds:s['drawing_cm']=bounds[name]
        (output/'Imports'/(name+'.json')).write_text(json.dumps(s,indent=1,default=str)+'\n')
        u.log(f"Fieldwork {name} {len(slots)} verified material slots and {len(s['body_setups'])} convex components")
