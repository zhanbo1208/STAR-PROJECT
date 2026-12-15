"""Compare the solved joints to the second sweep of the saved launch and shipping transforms."""
from pathlib import Path
import json
import itertools
import argparse

def joints():
    allowed={}
    def permit(pair,left,right):
        allowed[pair]=set(a+' + '+b for a,b in itertools.product(left,right))
    permit('CrewStick / CrewInterior',['M_Metal_Bare'],['Moulded concertina boot','Gimbal mounting plate','Control pedestal'])
    for control in ('CrewThrottle','CrewLiftLever'):
        permit(control+' / CrewInterior',['M_Metal_Bare'],['Throttle guide slot'])
    permit('StairCassetteDoor / CrewFuselage',['M_Cockpit_FrameMatte','M_Hull_Paint'],['Cassette door hinge'])
    for stair in ('LowerStair','UpperStair'):
        permit(stair+' / '+stair+'Rail',['Rail pin','Fixed rail socket'],['Boarding stanchion','Rail socket'])
    for leg in ('AftPort','AftStarboard','NosePort','NoseStarboard'):
        permit(leg+'Shoe / '+leg+'Leg',
               ['Barrel wiper','Gland sleeve','Main oleo barrel','Cylinder restraint band','Rolled barrel hoop','Axle end taper'],
               ['Stationary polished ram','Polished wear limit'])
        permit(leg+'Pad / '+leg+'Shoe',['Gimbal cup','Ball race','Swivel boot','Bellows fold'],
               ['Foot pitch bearing','Ankle fork cheek','Axle end taper'])
    return allowed

def check(root):
    studied=json.loads((root/'Clearances.json').read_text())
    actual=json.loads((root/'Underbelly.json').read_text())
    allowed=joints()
    assert studied['samples']==actual['samples']==201
    assert studied['comparisons']==actual['comparisons']>=103615
    assert set(actual['contacts'])==set(studied['sources']),actual['contacts'].keys()^studied['sources'].keys()
    for key,hit in actual['contacts'].items():
        expected=studied['contacts'][key]
        assert key in allowed,key
        links=studied['sources'][key].keys()
        assert links<=allowed[key],(key,links-allowed[key])
        for field in ('intervals','pairs','sample','left','right'):
            assert expected[field]==hit[field],(key,field,expected[field],hit[field])
    for name in actual['centres_and_radii_cm']:
        assert actual['centres_and_radii_cm'][name]==studied['centres_and_radii_cm'][name],name
    assert not any('GearBay' in k for k in actual['contacts'])
    print(actual['samples'],'poses,',actual['comparisons'],'pair tests,',len(actual['contacts']),'mating interfaces, no additional contacts')
    return True

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('evidence',type=Path,nargs='?',default=Path(__file__).resolve().parents[2]/'Build/Fieldwork/Evidence/After')
    check(p.parse_args().evidence)
