#!/usr/bin/env python3
"""Independent exact field and conservative nearby-triangle retirement replay."""
import copy,importlib.util,json,math
from fractions import Fraction as F
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('overlay',ROOT/'scripts/reference-scale-morph.py');o=importlib.util.module_from_spec(s);s.loader.exec_module(o)
def verify_case(d):
    common=d['correspondence'];points=[tuple(F(x) for x in v['cube'][:2]) for v in common['vertices']]
    target=d['target'];target_points=[tuple(F(x) for x in v['cube'][:2]) for v in target];indices=d['target_indices'];assert len(indices)%3==0
    triangles=[indices[i:i+3] for i in range(0,len(indices),3)]
    displayed={v['id']:v for v in d['displayed']};assert len(displayed)==len(d['displayed'])==len(points) and sorted(displayed)==list(range(len(points)))
    actual=[tuple(F(d['origin_m'][c])+F(displayed[i]['local_cm'][c])/100 for c in range(3)) for i in range(len(points))]
    desired=[];expected_colors=[]
    for p in points:
        hits=[]
        for ids in triangles:
            w=o.weights(p,[target_points[i] for i in ids])
            if min(w)>=0:
                hits.append((tuple(sum(w[j]*F(target[i]['world_m'][c]) for j,i in enumerate(ids)) for c in range(3)),tuple(sum(w[j]*target[i]['color'][c] for j,i in enumerate(ids)) for c in range(4))))
        assert hits and len(set(hits))==1;desired.append(hits[0][0]);expected_colors.append(hits[0][1])
    errors=[math.sqrt(sum(float(a-b)**2 for a,b in zip(x,y))) for x,y in zip(actual,desired)];near_errors=[];near_count=0
    for ids in common['triangles']:
        assert len(ids)==3 and len(set(ids))==3 and all(type(i) is int and 0<=i<len(points) for i in ids)
        box=[actual[i] for i in ids]+[desired[i] for i in ids];camera=[F(x) for x in d['camera_m']]
        nearest=[min(max(camera[c],min(v[c] for v in box)),max(v[c] for v in box)) for c in range(3)]
        if sum((a-b)**2 for a,b in zip(nearest,camera))<=1000**2:
            near_count+=1;near_errors.extend(errors[i] for i in ids)
    color_errors=[]
    for i in range(len(points)):
        c=displayed[i]['color'];assert len(c)==4 and all(type(v) is int and 0<=v<=255 for v in c)
        color_errors.extend(float(abs(F(c[channel])-expected_colors[i][channel])) for channel in range(4))
    measured={'maximum_displacement_m':max(errors),'maximum_near_displacement_m':max(near_errors,default=0),'maximum_channel_error':max(color_errors)}
    for k,v in measured.items():assert math.isfinite(d[k]) and abs(d[k]-v)<1e-8,(k,d[k],v)
    assert d['near_triangles']==near_count and d['triangles']==len(common['triangles'])
    assert d['ready']==(measured['maximum_displacement_m']<=.15 and measured['maximum_near_displacement_m']<=.005 and measured['maximum_channel_error']<=.5+1e-9)
def verify(d):
    assert set(d)=={'fractional','near_interior','far_control'}
    for record in d.values():verify_case(record)
    assert d['fractional']['ready'] and not d['near_interior']['ready'] and d['far_control']['ready']
    assert d['near_interior']['near_triangles']==2 and d['far_control']['near_triangles']==0
    camera=d['near_interior']['camera_m'];assert all(math.dist(v['world_m'],camera)>1000 for v in d['near_interior']['target'])
def main():
    folder=ROOT/'evidence/phase-6/morph/retirement';d=json.loads((folder/'fixture.json').read_text());verify(d);rejected=[]
    for name,mutate in [
        ('false near acceptance',lambda d:d['near_interior'].__setitem__('ready',True)),
        ('near interior omitted',lambda d:d['near_interior'].__setitem__('near_triangles',0)),
        ('wrong displacement',lambda d:d['fractional'].__setitem__('maximum_displacement_m',1)),
        ('wrong target color',lambda d:d['fractional']['target'][0]['color'].__setitem__(0,255)),
        ('changed displayed float',lambda d:d['fractional']['displayed'][0]['local_cm'].__setitem__(2,10000)),
        ('missing displayed vertex',lambda d:d['fractional']['displayed'].pop()),
        ('missing triangle count',lambda d:d['fractional'].__setitem__('triangles',0)),
        ('nonfinite color error',lambda d:d['fractional'].__setitem__('maximum_channel_error',float('nan'))),
    ]:
        bad=copy.deepcopy(d);mutate(bad)
        try:verify(bad)
        except (AssertionError,ValueError,IndexError,KeyError):rejected.append(name)
        else:raise AssertionError('accepted '+name)
    routes={name:json.loads((folder/f'{name}.json').read_text()) for name in ['pole','edge','corner','descent','ascent','opposite','south','unchanged']}
    for name,r in routes.items():
        assert r['status']=='ready' and 0<r['target_patches']<=384 and 0<r['source_regions']<=768 and 0<r['triangles']<=400000 and 0<=r['near_triangles']<=r['triangles']
        if name!='ascent':assert r['near_triangles']>0
        for k,limit in [('maximum_displacement_m',.15),('maximum_near_displacement_m',.005),('maximum_channel_error',.5+1e-9)]:assert math.isfinite(r[k]) and 0<=r[k]<=limit
    recovery={name:json.loads((folder/f'recovery-{name}.json').read_text()) for name in ['edge','opposite']}
    for r in recovery.values():
        assert r['status']=='ready' and r['initial_retarget']=='capacity' and r['held_snapshot_reusable'] is True and r['retirement_camera']=='latest third destination' and r['resumed_samples']==5
        assert 0<r['compact_patches']<=384 and 0<r['new_regions']<=768
        assert 0<=r['maximum_retirement_displacement_m']<=.15 and 0<=r['maximum_near_retirement_displacement_m']<=.005 and 0<=r['maximum_retirement_color_error']<=.5+1e-9
    print(json.dumps({'status':'pass','capacity_recovery':recovery,'scope':'Portable affine-field retirement assessment; no native endpoint swap or visible acceptance','small_cases':3,'routes':routes,'rejected_corruptions':rejected},indent=2))
if __name__=='__main__':main()
