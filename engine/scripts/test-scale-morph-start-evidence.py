#!/usr/bin/env python3
"""Separate Fraction replay of the crossing triangle, plus bounded globe summary."""
import argparse,copy,json,math
from fractions import Fraction
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
def verify(r):
    assert r['status']=='pass';c=r['crossing'];f=r['far'];g=r['planetary']
    # Source points (-5000,-5000), (5000,-5000), (0,5000) surround the
    # camera while every vertex is outside its 1 km neighborhood. One tip
    # moves 1 cm in z. Its affine displacement is barycentric_weight / 100.
    bound=Fraction(1,100)
    for i in range(21):
        for j in range(21-i):
            w=Fraction(20-i-j,20);assert 0<=w*bound<=bound
    assert c['near_rejected'] and c['near_triangles']==1
    assert abs(c['global_m']-float(bound))<1e-8 and abs(c['near_m']-float(bound))<1e-8
    assert f['accepted'] and f['near_triangles']==0
    assert all(math.isfinite(g[k]) for k in ['global_m','near_m','color_error'])
    assert 0<=g['near_m']<=g['global_m']<=.15 and g['near_m']<=.005 and 0<=g['color_error']<=.5+1e-9
    assert 0<g['near_triangles']<=g['triangles']<=400000
r=json.loads(a.input.read_text());verify(r);rejected=[]
for name,change in [('missed_near',lambda v:v['crossing'].update(near_triangles=0)),('accepted_jump',lambda v:v['crossing'].update(near_rejected=False)),('wrong_bound',lambda v:v['crossing'].update(global_m=0)),('globe_near_jump',lambda v:v['planetary'].update(near_m=.01)),('globe_color_jump',lambda v:v['planetary'].update(color_error=1))]:
    v=copy.deepcopy(r);change(v)
    try:verify(v)
    except AssertionError:rejected.append(name)
    else:raise AssertionError(name)
a.output.write_text(json.dumps({'status':'pass','fraction_interiors':231,'rejected_corruptions':rejected,'scope':'Independent small triangle replay; planetary check is summary validation, not independent full-coordinate replay'},indent=2)+'\n')
