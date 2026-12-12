#!/usr/bin/env python3
"""Compare actual C++ retarget endpoints/coverage with a separate Fraction overlay."""
import copy, importlib.util, json, math
from fractions import Fraction as F
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('oracle',ROOT/'scripts/reference-scale-retarget.py');o=importlib.util.module_from_spec(s);s.loader.exec_module(o)
def inputs():
    record=json.loads((ROOT/'evidence/phase-6/morph/upload-near/fixture.json').read_text())
    shared=record['correspondence'];points=[tuple(F(x) for x in v['cube'][:2]) for v in shared['vertices']]
    source=[o.o.triangle([points[i] for i in t]) for t in shared['triangles']];positions={}
    snapshot=next(s for s in record['samples'] if s['alpha']==.5)
    for patch in snapshot['patches']:
        for index,*local in patch['vertices']:positions[points[index]]=tuple(F(patch['origin_m'][c])+F(local[c])/100 for c in range(3))
    return source,positions

def verify(data):
    source,current=inputs();corners=[(F(0),F(0)),(F(4),F(0)),(F(4),F(4)),(F(0),F(4))]
    for name,centre,height in [('reverse',(F(2),F(2)),F(5)),('third_target',(F(3),F(1)),F(8))]:
        record=data[name];assert record['status']=='ready'
        target=[o.o.triangle([corners[i],corners[(i+1)%4],centre]) for i in range(4)]
        finish={p:(p[0],p[1],F(6371000)) for p in corners};finish[centre]=(centre[0],centre[1],F(6371000)+height)
        expected=o.o.overlay(source,target);expected_points={p for _,_,t in expected for p in t}
        points=[tuple(F(x) for x in v['cube'][:2]) for v in record['vertices']]
        assert len(set(points))==len(points) and set(points)==expected_points
        for p,v in zip(points,record['vertices']):
            assert F(v['cube'][2])==2**22
            for label,tris,values in [('before_m',source,current),('after_m',target,finish)]:
                exact=o.value(p,tris,values);actual=v[label];assert len(actual)==3
                assert all(math.isfinite(a) and abs(a-float(e))<1e-8 for a,e in zip(actual,exact))
        actual_triangles=[]
        for ids in record['triangles']:
            assert len(ids)==3 and all(type(i) is int and 0<=i<len(points) for i in ids)
            tri=[points[i] for i in ids];assert o.o.orient(*tri)>0
            actual_triangles.append(tuple(sorted(tri)))
        assert sorted(actual_triangles)==sorted(tuple(sorted(t)) for _,_,t in expected)
        # Recheck triangle interiors against source/target affine fields.
        for ids in record['triangles']:
            tri=[points[i] for i in ids];centre=tuple(sum(p[d] for p in tri)/3 for d in range(2))
            for label,tris,values in [('before_m',source,current),('after_m',target,finish)]:
                exact=o.value(centre,tris,values)
                assert all(abs(sum(record['vertices'][i][label][d] for i in ids)/3-float(exact[d]))<1e-8 for d in range(3))

def main():
    folder=ROOT/'evidence/phase-6/morph/retarget';data=json.loads((folder/'fixture.json').read_text());verify(data);rejected=[]
    for name,mutate in [
        ('obsolete source height',lambda d:d['reverse']['vertices'][0]['before_m'].__setitem__(2,6371005)),
        ('wrong target field',lambda d:d['third_target']['vertices'][0]['after_m'].__setitem__(2,6371020)),
        ('missing triangle',lambda d:d['reverse']['triangles'].pop()),
        ('duplicate triangle',lambda d:d['reverse']['triangles'].append(d['reverse']['triangles'][0])),
        ('reversed triangle',lambda d:d['reverse']['triangles'][0].reverse()),
        ('rounded rational key',lambda d:next(v for v in d['third_target']['vertices'] if '/' in v['cube'][0])['cube'].__setitem__(0,'1')),
        ('wrong cube face',lambda d:d['reverse']['vertices'][0]['cube'].__setitem__(2,'0')),
        ('nonfinite endpoint',lambda d:d['reverse']['vertices'][0]['before_m'].__setitem__(0,float('nan'))),
    ]:
        bad=copy.deepcopy(data);mutate(bad)
        try:verify(bad)
        except (AssertionError,ValueError,IndexError):rejected.append(name)
        else:raise AssertionError('accepted '+name)
    routes={name:json.loads((folder/f'{name}.json').read_text()) for name in ['pole','edge','corner','descent','ascent','opposite','south','unchanged']}
    for record in routes.values():
        assert record['status']=='ready' and 0<record['snapshot_regions']<=768 and 0<record['snapshot_vertices']<=200000
        assert 0<record['regions']<=768 and 0<record['vertices']<=200000 and 0<record['triangles']<=400000
        assert record['pair_tests']<=64000000 and record['intersections']<=1000000
        assert math.isfinite(record['maximum_shared_endpoint_difference_m']) and record['maximum_shared_endpoint_difference_m']<=1e-7
        assert [v['alpha'] for v in record['samples']]==[0,.25,.5,.75,1]
        assert all(math.isfinite(v['maximum_error_m']) and 0<=v['maximum_error_m']<=.15 and math.isfinite(v['maximum_near_error_m']) and 0<=v['maximum_near_error_m']<=.005 and math.isfinite(v['maximum_channel_error']) and 0<=v['maximum_channel_error']<=.5+1e-9 for v in record['samples'])
    third={name:json.loads((ROOT/'evidence/phase-6/morph/retarget-third'/f'{name}.json').read_text()) for name in routes}
    for name,record in third.items():
        if name in ('edge','opposite'):
            assert record['status']=='capacity' and record['reason']=='intermediate region budget exceeded'
            assert record['partial_vertices']==record['partial_triangles']==record['partial_regions']==0 and record['displayed_snapshot_reusable'] is True
        else:
            assert record['status']=='ready' and 0<record['regions']<=768 and 0<record['vertices']<=200000 and 0<record['triangles']<=400000
            assert [v['alpha'] for v in record['samples']]==[0,.25,.5,.75,1]
            assert all(math.isfinite(v['maximum_error_m']) and 0<=v['maximum_error_m']<=.15 and math.isfinite(v['maximum_near_error_m']) and 0<=v['maximum_near_error_m']<=.005 and math.isfinite(v['maximum_channel_error']) and 0<=v['maximum_channel_error']<=.5+1e-9 for v in record['samples'])
    print(json.dumps({'status':'pass','third_destination_samples':30,'bounded_third_destination_rejections':['edge','opposite'],'third_destinations':third,'scope':'Independent exact small-fixture comparison to actual C++ retargeting; planetary witness/topology/float/color replay in C++; no native retarget publication','fixture_cases':2,'planetary_samples':40,'routes':routes,'rejected_corruptions':rejected},indent=2))
if __name__=='__main__':main()
