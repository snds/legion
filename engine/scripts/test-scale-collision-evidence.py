#!/usr/bin/env python3
"""Replay real physics/geometry agreements and prove the verifier rejects mismatches."""
import copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('collision',root/'scripts/verify-scale-collision-mcp.py');v=importlib.util.module_from_spec(s);s.loader.exec_module(v)
p=root/'evidence/phase-6/collision/verified-native/collision.json'
r=json.loads(p.read_text());assert r['status']=='pass' and all(c['passed'] for c in r['checks']) and len(r['cases'])==18
for c in r['cases']:v.verify_physics(c['result'])
v.verify_physics(r['retained_query'])
for a in r['audits']:assert a['collision_components_ready'] and a['pending_collision_disabled'] and a['matches'] and a['shared_upload_positions_exact'] and a['collision_peak_jobs']<=4
assert all(0<=s['collision_running_jobs']<=4 and s['collision_peak_jobs']<=4 for s in r['samples'])
base=r['cases'][0]['result'];shift=lambda p:[p[0]+1,p[1],p[2]]
mutations=[('physics_hit',False),('physics_world_hit',False),('physics_world_owned',False),('physics_position_m',shift(base['physics_position_m'])),('physics_world_position_m',shift(base['physics_world_position_m'])),('physics_distance_m',base['physics_distance_m']+1),('physics_normal',[0,0,0]),('physics_normal',[-x for x in base['physics_normal']]),('physics_trace_ms',-1),('stale',True)]
for key,value in mutations:
 bad=copy.deepcopy(base);bad[key]=value
 try:v.verify_physics(bad)
 except (AssertionError,KeyError,ValueError):pass
 else:raise AssertionError(f'Accepted corrupted {key}')
miss=copy.deepcopy(r['cases'][2]['result']);assert not miss['hit'];miss['physics_hit']=True
try:v.verify_physics(miss)
except AssertionError:pass
else:raise AssertionError('Accepted invented physics hit')
print(f'19 physics/query agreements replayed; {len(mutations)+1} corrupted comparisons rejected; bounded jobs and body audits verified.')
