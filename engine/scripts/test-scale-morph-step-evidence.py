#!/usr/bin/env python3
"""Separate rational fixture replay for affine-field step measurements."""
import copy,json,math
from fractions import Fraction as F
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];FOLDER=ROOT/'evidence/phase-6/morph/step'
def verify(r):
    assert r['status']=='pass'
    delta=[[F(b-a,100) for a,b in zip(x,y)] for x,y in zip(r['before_cm'],r['after_cm'])]
    squared=max(sum(v*v for v in d) for d in delta);bound=math.sqrt(squared)
    assert squared==25
    for key in ['near','reverse']:
        row=r[key];assert row['checked_triangles']==row['near_triangles']==1
        assert math.isfinite(row['maximum_displacement_m']) and abs(row['maximum_displacement_m']-bound)<1e-12
        assert row['maximum_near_displacement_m']==row['maximum_displacement_m']
    assert r['far']['checked_triangles']==1 and r['far']['near_triangles']==0 and r['far']['maximum_displacement_m']==bound and r['far']['maximum_near_displacement_m']==0
    assert r['unchanged']['maximum_displacement_m']==r['unchanged']['maximum_near_displacement_m']==0
    # Independent barycentric interior checks against the vertex-norm bound.
    for i in range(21):
        for j in range(21-i):
            weights=[F(i,20),F(j,20),F(20-i-j,20)]
            d=[sum(weights[k]*delta[k][axis] for k in range(3)) for axis in range(3)]
            assert sum(x*x for x in d)<=squared
r=json.loads((FOLDER/'fixture.json').read_text());verify(r);rejected=[]
for name,mutate in [
 ('wrong vertex motion',lambda d:d['after_cm'][2].__setitem__(0,400)),
 ('missed near triangle',lambda d:d['near'].__setitem__('near_triangles',0)),
 ('understated global bound',lambda d:d['near'].__setitem__('maximum_displacement_m',4)),
 ('nonfinite bound',lambda d:d['near'].__setitem__('maximum_displacement_m',float('nan'))),
 ('false far-camera neighborhood',lambda d:d['far'].__setitem__('near_triangles',1)),
 ('missing checked triangle',lambda d:d['reverse'].__setitem__('checked_triangles',0)),
]:
 d=copy.deepcopy(r);mutate(d)
 try:verify(d)
 except (AssertionError,KeyError,ValueError):rejected.append(name)
 else:raise AssertionError('accepted '+name)
routes={}
for name in ['pole','edge','corner','descent','ascent','opposite','south','unchanged']:
 d=json.loads((FOLDER/f'{name}.json').read_text());assert d['status']=='pass' and d['route']==name and [x['index'] for x in d['steps']]==list(range(1,61))
 for step in d['steps']:
  for camera in ['source_camera','destination_camera']:
   x=step[camera];assert 0<=x['near_triangles']<=x['checked_triangles']<=400000 and x['checked_triangles']>0
   assert all(math.isfinite(x[k]) and x[k]>=0 for k in ['maximum_displacement_m','maximum_near_displacement_m'])
   assert x['maximum_near_displacement_m']<=x['maximum_displacement_m']
   if not x['near_triangles']:assert x['maximum_near_displacement_m']==0
 routes[name]={'maximum_step_m':max(x['source_camera']['maximum_displacement_m'] for x in d['steps']),
               'maximum_source_near_triangle_bound_m':max(x['source_camera']['maximum_near_displacement_m'] for x in d['steps']),
               'maximum_destination_near_triangle_bound_m':max(x['destination_camera']['maximum_near_displacement_m'] for x in d['steps'])}
print(json.dumps({'status':'pass','planetary_steps':480,'camera_assessments':960,'rational_interior_samples':231,'rejected_corruptions':rejected,'routes':routes,'scope':'Small independent Fraction replay; planetary aggregate validation. Nearby bounds include entire conservatively selected triangles, not certified pixel errors or visual acceptance.'},indent=2))
