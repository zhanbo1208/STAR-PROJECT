"""Run in the full editor with FIELDWORK_FAMILIES listing the measured FBX batches."""
from pathlib import Path
import os,runpy,json
import unreal as u

root=Path(__file__).resolve().parents[2]
out=Path(os.environ['FIELDWORK_EVIDENCE'])/'After'/'Imports'
lib=runpy.run_path(str(root/'Tools/ImportSurveyMeshes.py'))
for family in os.environ['FIELDWORK_FAMILIES'].split(','):
    assert family.isidentifier()
    manifest=root/'ArtSource'/'Fieldwork'/family/'Meshes.json'
    receipt=out/(family+'.json')
    lib['import_family'](manifest,receipt,incremental=True)
    for name,record in json.loads(receipt.read_text(encoding='utf-8-sig')).items():
        counts=[item['triangles'] for item in record['levels']]
        assert counts[0]>=counts[1]>=counts[2]>0
        assert record['simple_collision_shapes']==record['convex_collision_shapes']==0
        u.log(f'Fieldwork {name} LOD {counts} bounds delta {record["bounds_error_cm"]:.5f} cm')
