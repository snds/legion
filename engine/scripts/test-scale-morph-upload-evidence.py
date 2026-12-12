#!/usr/bin/env python3
"""Replay saved upload floats; never treat absent near witnesses as precision proof."""
import copy, importlib.util, json, math, struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('oracle',ROOT/'scripts/test-scale-morph-evidence.py')
oracle=importlib.util.module_from_spec(spec);spec.loader.exec_module(oracle)
ALPHAS=[0,.25,.5,.75,1]
NAMES=['pole','edge','corner','descent','ascent','opposite','south','unchanged']
def verify_fixture(data):
    source=data['correspondence'];oracle.verify(source,True)
    assert [s['alpha'] for s in data['samples']]==ALPHAS
    for sample in data['samples']:
        seen={};triangles=[];error=0
        for patch in sample['patches']:
            origin=patch['origin_m'];assert len(origin)==3 and all(math.isfinite(x) and x%256==0 for x in origin)
            ids=[]
            for vertex in patch['vertices']:
                index,*local=vertex;assert type(index) is int and 0<=index<len(source['vertices']) and len(local)==3
                assert all(math.isfinite(x) and struct.unpack('f',struct.pack('f',x))[0]==x for x in local)
                world=tuple(o*100+x for o,x in zip(origin,local));ids.append(index)
                if index in seen:assert seen[index]==world
                seen[index]=world
                v=source['vertices'][index];alpha=sample['alpha']
                desired=[a+(b-a)*alpha for a,b in zip(v['before_m'],v['after_m'])]
                error=max(error,math.dist([x*.01 for x in world],desired))
            indices=patch['indices'];assert len(indices)%3==0
            assert all(type(i) is int and 0<=i<len(ids) for i in indices)
            triangles.extend([[ids[i] for i in indices[j:j+3]] for j in range(0,len(indices),3)])
        assert len(seen)==len(source['vertices']) and triangles==source['triangles']
        assert error<=.15 and math.isfinite(sample['maximum_error_m']) and abs(error-sample['maximum_error_m'])<1e-9

def verify_routes(records):
    assert set(records)==set(NAMES)
    for name,r in records.items():
        assert r['status']=='ready' and 0<r['regions']<=768 and 0<r['vertices']<=200000 and 0<r['triangles']<=400000
        assert [s['alpha'] for s in r['samples']]==ALPHAS
        for s in r['samples']:
            assert all(math.isfinite(s[k]) for k in ['maximum_error_m','maximum_near_error_m','build_ms'])
            assert 0<=s['maximum_near_error_m']<=.005 and s['maximum_near_error_m']<=s['maximum_error_m']<=.15 and s['build_ms']>=0
            assert type(s['near_vertices']) is int and 0<=s['near_vertices']<=r['vertices']
            if s['near_vertices']==0:assert s['maximum_near_error_m']==0
        if name!='ascent':assert r['samples'][-1]['near_vertices']>0
    return True

def main():
    folder=ROOT/'evidence/phase-6/morph/upload-near'
    fixture=json.loads((folder/'fixture.json').read_text());verify_fixture(fixture)
    records={name:json.loads((folder/f'{name}.json').read_text()) for name in NAMES};verify_routes(records)
    mutations=[]
    for name,mutate in [
        ('missing sample',lambda d:d['samples'].pop()),
        ('changed float',lambda d:d['samples'][2]['patches'][0]['vertices'][0].__setitem__(1,123456)),
        ('unrepresentable float',lambda d:d['samples'][2]['patches'][0]['vertices'][0].__setitem__(1,.1)),
        ('wrong precision report',lambda d:d['samples'][2].__setitem__('maximum_error_m',.14)),
        ('missing triangle',lambda d:d['samples'][2]['patches'][0]['indices'].__delitem__(slice(0,3))),
        ('invalid index',lambda d:d['samples'][2]['patches'][0]['indices'].__setitem__(0,-1)),
        ('origin lattice',lambda d:d['samples'][2]['patches'][0]['origin_m'].__setitem__(0,.5)),
    ]:
        data=copy.deepcopy(fixture);mutate(data)
        try:verify_fixture(data)
        except (AssertionError,ValueError,IndexError,OverflowError):mutations.append(name)
        else:raise AssertionError('accepted '+name)
    for name,mutate in [
        ('absent near proof',lambda d:d['corner']['samples'][-1].__setitem__('near_vertices',0)),
        ('near over budget',lambda d:d['pole']['samples'][0].__setitem__('maximum_near_error_m',.006)),
        ('global over budget',lambda d:d['ascent']['samples'][0].__setitem__('maximum_error_m',.16)),
        ('nonfinite timing',lambda d:d['pole']['samples'][0].__setitem__('build_ms',float('nan'))),
    ]:
        data=copy.deepcopy(records);mutate(data)
        try:verify_routes(data)
        except AssertionError:mutations.append(name)
        else:raise AssertionError('accepted '+name)
    samples=[s for r in records.values() for s in r['samples']]
    result={'status':'pass','scope':'Independent float replay for rational fixture; planetary summaries checked against limits and nonempty target coverage. Full planetary float replay runs inside C++ test executable. No native publication.','samples':len(samples),'maximum_error_m':max(s['maximum_error_m'] for s in samples),'maximum_near_error_m':max(s['maximum_near_error_m'] for s in samples),'maximum_regions':max(r['regions'] for r in records.values()),'rejected_corruptions':mutations,'routes':records}
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
