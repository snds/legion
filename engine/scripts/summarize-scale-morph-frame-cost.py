#!/usr/bin/env python3
"""Validate and summarize recorded standalone morph-frame wall timings."""
import argparse,json,math,statistics
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--folder',type=Path,required=True);a=p.parse_args();routes={}
for route in ['pole','opposite']:
    d=json.loads((a.folder/f'{route}.json').read_text());assert d['status']=='pass' and d['route']==route and d['samples']==len(d['frames'])==60
    assert 0<d['regions']<=768 and 0<d['triangles']<=400000 and d['vertex_color_pairs_checked']>0 and d['vertex_color_pairs_checked']%60==0
    for i,row in enumerate(d['frames']):
        assert abs(row['alpha']-(i+1)/60)<1e-12
        assert all(math.isfinite(row[k]) and row[k]>=0 for k in ['geometry_ms','color_ms','release_ms','total_ms'])
        assert abs(row['geometry_ms']+row['color_ms']+row['release_ms']-row['total_ms'])<1e-8
    routes[route]={key:{'mean':statistics.mean(values),'p95':sorted(values)[56],'max':max(values)} for key in ['geometry_ms','color_ms','release_ms','total_ms'] for values in [[row[key] for row in d['frames']]]}
print(json.dumps({'status':'pass','scope':'Standalone per-frame wall time, not native/GPU FPS','samples_per_route':60,'routes':routes},indent=2))
