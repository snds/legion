#!/usr/bin/env python3
"""Compare actual C++ correspondence output against a Python exact oracle."""
import argparse,copy,importlib.util,json,math,subprocess
from pathlib import Path
from fractions import Fraction as F
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('oracle',ROOT/'scripts/reference-scale-morph.py');o=importlib.util.module_from_spec(s);s.loader.exec_module(o)

def fixture(fan=False):
    corners=[(0,0),(4,0),(4,4),(0,4)] if fan else [(0,0),(2,0),(2,2),(0,2)]
    if fan:
        before=[o.triangle([corners[i],corners[(i+1)%4],(2,2)]) for i in range(4)]
        after=[o.triangle([corners[i],corners[(i+1)%4],(1,2)]) for i in range(4)]
        ha={tuple(map(F,p)):F(0) for p in corners};hb=dict(ha);ha[(F(2),F(2))]=F(5);hb[(F(1),F(2))]=F(3)
    else:
        before=[o.triangle([corners[i] for i in t]) for t in [(0,1,2),(0,2,3)]]
        after=[o.triangle([corners[i] for i in t]) for t in [(0,1,3),(1,2,3)]]
        ha={tuple(map(F,p)):F(h) for p,h in zip(corners,[0,10,0,10])};hb=dict(ha)
    return before,after,ha,hb

def verify(data,fan=False):
    assert data['status']=='ready'
    before,after,ha,hb=fixture(fan)
    expected=o.overlay(before,after);expected_cells={tuple(sorted(t)) for _,_,t in expected}
    points=[tuple(F(x) for x in v['cube']) for v in data['vertices']]
    assert len(points)==len(set(points)) and all(p[2]==1<<22 for p in points)
    assert {p[:2] for p in points}=={p for _,_,t in expected for p in t}
    cells=[]
    for ids in data['triangles']:
        assert len(ids)==3 and all(isinstance(i,int) and 0<=i<len(points) for i in ids)
        t=[points[i][:2] for i in ids];assert o.orient(*t)>0;cells.append(tuple(sorted(t)))
    assert len(cells)==len(set(cells)) and set(cells)==expected_cells
    maximum_error=0
    for p,v in zip(points,data['vertices']):
        for name,tris,heights in [('before_m',before,ha),('after_m',after,hb)]:
            values=[]
            for t in tris:
                w=o.weights(p[:2],t)
                if min(w)>=0:values.append(o.interpolate(w,[heights[x] for x in t]))
            assert values and len(set(values))==1
            expected_position=[float(p[0]),float(p[1]),6371000+float(values[0])]
            actual=v[name];assert len(actual)==3 and all(math.isfinite(x) for x in actual)
            error=math.dist(actual,expected_position);assert error<1e-8;maximum_error=max(maximum_error,error)
    return {'triangles':len(cells),'vertices':len(points),'maximum_endpoint_error_m':maximum_error}

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=ROOT/'evidence/phase-6/morph/correspondence');args=parser.parse_args()
    out=args.output;out.mkdir(parents=True,exist_ok=True)
    if (out/'oracle-comparison.json').exists():raise FileExistsError('Preserve the recorded comparison')
    records={};checks={}
    for name,flag,fan in [('diagonal','--json',False),('rational','--rational-json',True)]:
        data=json.loads(subprocess.check_output([str(ROOT/'build/morph-release/planet-morph-tests'),flag],text=True));checks[name]=verify(data,fan);records[name]=data
        (out/f'{name}.json').write_text(json.dumps(data,indent=2)+'\n')
    mutations=[]
    def bad(name,change):
        data=copy.deepcopy(records['diagonal']);change(data)
        try:verify(data)
        except (AssertionError,ValueError,IndexError):mutations.append(name)
        else:raise AssertionError('Accepted corruption: '+name)
    bad('missing triangle',lambda d:d['triangles'].pop())
    bad('duplicate triangle',lambda d:d['triangles'].append(d['triangles'][0]))
    bad('reversed triangle',lambda d:d['triangles'][0].reverse())
    bad('invalid index',lambda d:d['triangles'][0].__setitem__(0,999))
    bad('wrong before height',lambda d:d['vertices'][0]['before_m'].__setitem__(2,6371020))
    bad('wrong after height',lambda d:d['vertices'][0]['after_m'].__setitem__(2,6371020))
    bad('nonfinite endpoint',lambda d:d['vertices'][0]['after_m'].__setitem__(0,float('nan')))
    bad('wrong exact parameter',lambda d:d['vertices'][0]['cube'].__setitem__(0,'1/3'))
    result={'status':'pass','scope':'Actual C++ output compared with exact Python fixtures; not native smoothing','fixtures':checks,'rejected_corruptions':mutations}
    (out/'oracle-comparison.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
