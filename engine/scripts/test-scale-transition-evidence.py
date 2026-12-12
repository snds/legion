#!/usr/bin/env python3
"""Replay all transition records and reject corrupted evidence."""
import argparse,copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('v',root/'scripts/verify-scale-flight-mcp.py');v=importlib.util.module_from_spec(s);s.loader.exec_module(v)
parser=argparse.ArgumentParser();parser.add_argument('--folder',type=Path,default=root/'evidence/phase-6/transitions');parser.add_argument('--routes',nargs='+',default=['stationary','descent','edge','corner','pole']);args=parser.parse_args();out=args.folder
records=[]
for n in args.routes:
 r=json.loads((out/(n+'.json')).read_text());v.verify(r);v.verify_publications(r);v.transition.verify_transitions(r);records.append(r)
base=max(records,key=lambda r:len(r['transitions']))
assert base['transitions']
def first(r):return r['transitions'][0]
def ray(r):return first(r)['rays'][first(r)['witness_index']]
mutations=[
 lambda r:r.update(transition_probe_pending=True),
 lambda r:r.update(transition_skipped_busy=999),
 lambda r:first(r).update(publication=-1),
 lambda r:first(r).update(previous_publication=-1),
 lambda r:first(r).update(view_age_ms=1000),
 lambda r:first(r).update(view_seconds=-1),
 lambda r:first(r).update(probe_ms=float('nan')),
 lambda r:first(r).update(max_sampled_displacement_m=-1),
 lambda r:first(r).update(both_hit_count=99),
 lambda r:first(r).update(hit_change_count=99),
 lambda r:first(r).update(witness_index=-1),
 lambda r:ray(r).update(direction=[0,0,0]),
 lambda r:ray(r).update(ndc_x=99),
 lambda r:ray(r).update(before_m=-1),
 lambda r:first(r).update(before_triangle_m=[[0,0,0]]*3),
 lambda r:first(r).update(error='probe failed'),
 lambda r:first(r).update(width=1),
 lambda r:r['transitions'].append(copy.deepcopy(first(r))),
]
for i,mutate in enumerate(mutations):
 r=copy.deepcopy(base);mutate(r)
 try:v.transition.verify_transitions(r)
 except (AssertionError,ValueError,KeyError):continue
 raise AssertionError(f'corruption {i} accepted')
print(f'{len(records)} instrumented routes recomputed; 18 planted transition corruptions rejected.')

# Preserve real failures as regression evidence; never weaken coverage to pass them.
failures=root/'evidence/phase-6/transitions'
for path in ['attempt-1/corner.json','locked-attempt/stationary.json','occluded-attempt/stationary.json','raised-attempt/stationary.json']:
 r=json.loads((failures/path).read_text())
 try:v.verify(r)
 except AssertionError:continue
 raise AssertionError(f'rejected real recording now accepted: {path}')
v.verify(json.loads((failures/'reset-preflight.json').read_text()))
print('Four retained recording failures still rejected; fresh lifecycle preflight verified.')
