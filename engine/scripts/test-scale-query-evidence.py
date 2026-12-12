#!/usr/bin/env python3
"""Independently replay query witnesses and reject corrupted identity/geometry."""
import copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('query',root/'scripts/verify-scale-query-mcp.py');v=importlib.util.module_from_spec(s);s.loader.exec_module(v)
r=json.loads((root/'evidence/phase-6/surface-query/native-query.json').read_text());assert r['status']=='pass' and all(c['passed'] for c in r['checks'])
for case in r['cases']:v.verify(case['result'])
v.verify(r['pending_query']['result']);v.verify(r['stale_query'])
base=r['cases'][0]['result']
mutations=[('distance_m',base['distance_m']+1),('height_above_reference_m',base['height_above_reference_m']+1),('origin_m',[0,0,0]),('direction',[0,0,0]),('position_m',[0,0,0]),('triangle_m',[[0,0,0]]*3),('stale',True),('publication',0),('publication',float('inf')),('current_publication',base['publication']-1),('query_id',''),('state','running'),('worker_ms',-1),('hit',False),('hit','yes')]
for key,value in mutations:
 bad=copy.deepcopy(base);bad[key]=value
 try:v.verify(bad)
 except (AssertionError,ValueError,KeyError,ZeroDivisionError):pass
 else:raise AssertionError(f'Accepted corrupted {key}')
print(f'{len(r["cases"])+2} native query witnesses verified; {len(mutations)} corruptions rejected.')
