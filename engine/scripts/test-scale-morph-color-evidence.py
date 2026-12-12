#!/usr/bin/env python3
"""Replay displayed-color interpolation against exact rational triangle fields."""
import copy,importlib.util,json,math
from fractions import Fraction as F
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('geometry',ROOT/'scripts/test-scale-morph-evidence.py');g=importlib.util.module_from_spec(s);s.loader.exec_module(g)
def verify(data):
    g.verify(data['correspondence'],True)
    before,after,_,_=g.fixture(True)
    points=[tuple(F(x) for x in v['cube'][:2]) for v in data['correspondence']['vertices']]
    endpoints=[]
    for name,tris,centre in [('before_colors',before,(2,2)),('after_colors',after,(1,2))]:
        colors=data[name];assert len(colors)==5 and all(len(c)==4 and all(type(x) is int and 0<=x<=255 for x in c) for c in colors)
        source=dict(zip([(0,0),(4,0),(4,4),(0,4),centre],colors));values=[]
        for point in points:
            candidates=[]
            for tri in tris:
                w=g.o.weights(point,tri)
                if min(w)>=0:candidates.append(tuple(sum(w[i]*source[tri[i]][c] for i in range(3)) for c in range(4)))
            assert candidates and len(set(candidates))==1;values.append(candidates[0])
        endpoints.append(values)
    assert [s['alpha'] for s in data['samples']]==[0,.25,.5,.75,1]
    for sample in data['samples']:
        alpha=F(str(sample['alpha']));ids=[v['id'] for v in sample['vertices']]
        assert sorted(ids)==list(range(len(points))) and all(type(i) is int for i in ids)
        errors=[]
        for v in sample['vertices']:
            a,b=endpoints[0][v['id']],endpoints[1][v['id']];actual=v['color'];assert len(actual)==4 and all(type(c) is int and 0<=c<=255 for c in actual)
            for channel in range(4):
                exact=a[channel]*(1-alpha)+b[channel]*alpha;error=abs(F(actual[channel])-exact);assert error<=F(1,2)+F(1,10**9);errors.append(float(error))
        assert math.isfinite(sample['maximum_channel_error']) and abs(max(errors)-sample['maximum_channel_error'])<1e-9

def main():
    folder=ROOT/'evidence/phase-6/morph/colors';data=json.loads((folder/'fixture.json').read_text());verify(data);rejected=[]
    for name,mutate in [
        ('changed color byte',lambda d:d['samples'][2]['vertices'][0]['color'].__setitem__(0,255)),
        ('wrong source color',lambda d:d['before_colors'][0].__setitem__(0,255)),
        ('missing vertex',lambda d:d['samples'][1]['vertices'].pop()),
        ('duplicate vertex identity',lambda d:d['samples'][1]['vertices'][0].__setitem__('id',d['samples'][1]['vertices'][1]['id'])),
        ('missing alpha',lambda d:d['samples'].pop()),
        ('nonfinite error report',lambda d:d['samples'][0].__setitem__('maximum_channel_error',float('nan'))),
        ('wrong error report',lambda d:d['samples'][1].__setitem__('maximum_channel_error',0)),
    ]:
        bad=copy.deepcopy(data);mutate(bad)
        try:verify(bad)
        except (AssertionError,ValueError,IndexError):rejected.append(name)
        else:raise AssertionError('accepted '+name)
    routes={name:json.loads((folder/f'{name}.json').read_text()) for name in ['pole','edge','corner','descent','ascent','opposite','south','unchanged']}
    for record in routes.values():
        assert record['status']=='ready' and 0<record['regions']<=768 and [v['alpha'] for v in record['samples']]==[0,.25,.5,.75,1]
        assert all(math.isfinite(v['maximum_channel_error']) and 0<=v['maximum_channel_error']<=.5+1e-9 for v in record['samples'])
    print(json.dumps({'status':'pass','planetary_samples':40,'routes':routes,'scope':'Exact rational reference for actual C++ display-color output; no native shading acceptance','samples':5,'maximum_channel_error':max(s['maximum_channel_error'] for s in data['samples']),'rejected_corruptions':rejected},indent=2))
if __name__=='__main__':main()
