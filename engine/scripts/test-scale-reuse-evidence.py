#!/usr/bin/env python3
import copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'evidence/phase-6/reuse'
s=importlib.util.spec_from_file_location('v',root/'scripts/verify-scale-flight-mcp.py');v=importlib.util.module_from_spec(s);s.loader.exec_module(v)
for path in [out/(n+'.json') for n in ['stationary','descent','edge','corner','pole']]+[out/n/'edge.json' for n in ['edge-repeat-1','edge-repeat-2']]:
 r=json.loads(path.read_text());v.verify(r);v.verify_publications(r)
base=json.loads((out/'edge.json').read_text())
mutations=[lambda r:r['publications'][0].update(created=-1),lambda r:r['publications'][0].update(reused=999),lambda r:r['publications'][0].update(request_s=float('nan')),lambda r:r['publications'][0].update(worker_end_s=0),lambda r:r['publications'][0].update(worker_ms=0),lambda r:r['publications'][0].update(upload_wall_ms=0),lambda r:r['publications'][0].update(request_to_publication_ms=0),lambda r:r['publications'][0].update(upload_cpu_ms=100000),lambda r:r['publications'][1].update(publication=0),lambda r:r['views'][0].update(committed_camera_age_ms=-1)]
for mutate in mutations:
 r=copy.deepcopy(base);mutate(r)
 try:v.verify_publications(r)
 except (AssertionError,ValueError):continue
 raise AssertionError('corrupt scheduling evidence accepted')
print('Seven route records recomputed; ten planted scheduling corruptions rejected.')
