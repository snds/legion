#!/usr/bin/env python3
"""Mutation checks share the native driver's verifier; not independent review."""
import argparse,copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('driver',root/'scripts/verify-scale-morph-interruption-mcp.py');driver=importlib.util.module_from_spec(s);s.loader.exec_module(driver)
p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=json.loads(a.input.read_text());assert r['status']=='pass';driver.verify(r)
mutations=[('published_candidate',lambda v:v['ready'].update(candidate_published=True)),('lost_source',lambda v:v['ready'].update(published_states=61)),('wrong_session',lambda v:v['ready'].update(id='wrong')),('missing_vertices',lambda v:v['ready'].update(retained_vertices=0)),('wrong_snapshot',lambda v:v['ready'].update(snapshot_vertices=1)),('missing_world_witness',lambda v:v['ready'].update(retained_world_witnesses=3)),('oversized_candidate',lambda v:v['ready'].update(candidate_regions=769)),('camera_moved',lambda v:v.update(camera_held=False)),('late_publication',lambda v:v['held'].update(published_states=61)),('undrained_cancel',lambda v:v['cancellations'][0]['after'].update(worker_finished=False))]
if 'rejected' in r:
    mutations += [('failure_removed_surface',lambda v:v['rejected'].update(components=0)),('failure_lost_collision',lambda v:v['rejected'].update(retained_world_witnesses=0))]
if 'initial_global_displacement_m' in r['ready']:
    mutations += [('initial_near_jump',lambda v:v['ready'].update(initial_near_displacement_m=.01)),('initial_color_jump',lambda v:v['ready'].update(initial_color_error=1)),('wrong_initial_camera',lambda v:v['ready'].update(initial_camera_m=[0,0,0])),('missing_initial_triangles',lambda v:v['ready'].update(initial_checked_triangles=1))]
rejected=[]
for name,mutate in mutations:
    value=copy.deepcopy(r);mutate(value)
    try:driver.verify(value)
    except AssertionError:rejected.append(name)
    else:raise AssertionError('accepted '+name)
a.output.write_text(json.dumps({'status':'pass','scope':'Shared verifier mutation checks, not independent native review','rejected_corruptions':rejected},indent=2)+'\n');print(len(rejected),'corruptions rejected')
