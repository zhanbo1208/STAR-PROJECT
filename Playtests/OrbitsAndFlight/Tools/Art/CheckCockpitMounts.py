"""Read the six switch banks, quadrant seats and heel rests in the installed launch."""
from pathlib import Path
import sys,runpy
sys.dont_write_bytecode=True
globals().update({k:v for k,v in runpy.run_path(str(Path(__file__).with_name("SurveyInterior.py"))).items() if not k.startswith('_')})

def closer(upper,supports):
    return min(separation(upper,s) for s in supports)

out=Path(sys.argv[-1])
checks={}
for key,seats,brackets in (
    ('Screwed equipment module','Pilot side console casting','Switch plinth'),
    ('Throttle quadrant gate','Pilot side console casting','Quadrant shoe'),
    ('Console rolled edge','Pilot side console casting','Channel foot'),
    ('Seat pan','Seat scissor strut',''),
    ('Suspension pan','Seat pan',''),
    ('Slide end button','Suspension pan',''),
    ('Seat-back cushion rib','Pilot back',''),
    ('Heel pan traction rib','Heel pan',''),
    ('Deck joint','Recessed aisle tread runner','')):
    legs=find(brackets) if brackets else []
    deck=find(seats)
    cells=find(key)
    if key=='Deck joint' and not cells:continue
    if out.parent.name=='Recovery' and not cells and key in ('Suspension pan','Slide end button'):continue
    assert deck and cells,key
    raw=[closer(c,deck) for c in cells]
    seated=[closer(c,deck+legs) for c in cells]
    foot=[closer(c,deck) for c in legs]
    checks[key]=dict(support=seats,base_gaps_mm=raw,with_fittings_mm=seated,shoe_gaps_mm=foot)
    print(key,raw,'unseated',max(seated+foot))
    if key=='Screwed equipment module':assert len(cells)==6
    if out.parent.name=='After' and key!='Deck joint':
        assert max(seated+foot)<.45,key
out.write_text(json.dumps(checks,indent=2)+'\n')
