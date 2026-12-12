#!/usr/bin/env python3
"""Recompute real flight metrics and prove common evidence corruptions fail."""
import copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('flight',root/'scripts/verify-scale-flight-mcp.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
folder=root/'evidence/phase-6/flight'
for name in ['stationary','descent','edge','corner','pole']:m.verify(json.loads((folder/(name+'.json')).read_text()))
base=json.loads((folder/'descent.json').read_text())
def reject(change):
 r=copy.deepcopy(base);change(r)
 try:m.verify(r)
 except (AssertionError,ValueError,KeyError):return
 raise AssertionError('corrupt evidence was accepted')
for mutate in [lambda r:r.update(average_fps=r['average_fps']*1.1),lambda r:r.update(p95_frame_ms=0),
 lambda r:r.update(p99_frame_ms=0),lambda r:r.update(max_frame_ms=0),lambda r:r.update(truncated=True),
 lambda r:r.update(width=0),lambda r:r.update(duration_requested_s=60),lambda r:r.update(views=[]),
 lambda r:r['render_times_s'].__setitem__(-1,r['render_times_s'][-2]),
 lambda r:r['frame_numbers'].__setitem__(-1,r['frame_numbers'][-2]),
 lambda r:r['views'][0]['camera_m'].__setitem__(0,float('nan')),
 lambda r:r['views'][0].update(camera_distance_from_committed_m=1e10)]:reject(mutate)
print('Five actual route reports verified; twelve planted corruptions rejected.')
