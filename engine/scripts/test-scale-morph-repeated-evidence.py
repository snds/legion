#!/usr/bin/env python3
"""Shared-verifier mutation checks; not independent native review."""
import argparse,copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];s=importlib.util.spec_from_file_location('driver',root/'scripts/verify-scale-morph-repeated-mcp.py');driver=importlib.util.module_from_spec(s);s.loader.exec_module(driver)
p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=json.loads(a.input.read_text());assert r['status']=='pass';driver.verify(r)
mutations=[('unpublished',lambda v:v['completed'].update(candidate_published=False)),('same_transition',lambda v:v['completed'].update(source_id=v['completed']['id'])),('missing_source',lambda v:v['source_samples'].pop()),('wrong_source_row',lambda v:v['source_samples'][0].update(transition='wrong')),('initial_jump',lambda v:v['completed'].update(initial_near_displacement_m=.01)),('missing_retained_collision',lambda v:v['completed'].update(retained_world_witnesses=3)),('missing_new_state',lambda v:v['samples'].pop()),('new_collision_miss',lambda v:v['samples'][20]['traces'][0].update(world_owned=False)),('wrong_new_order',lambda v:v['samples'][20].update(index=19)),('rejected_published',lambda v:v['rejected'].update(candidate_published=True)),('rejected_source_removed',lambda v:v['rejected'].update(components=0)),('cancel_not_drained',lambda v:v['cancellations'][0]['after'].update(worker_finished=False)),('late_cancel_publication',lambda v:v['cancellations'][0]['after'].update(published_states=61)),('missing_renderer',lambda v:v['completed'].update(render_complete=False))]
mutations += [('staged_remaining',lambda v:v['completed'].update(staged_components=1)),('resident_budget',lambda v:v['completed'].update(peak_resident_components=1537)),('missing_staging_cancel',lambda v:v['cancellations'].pop(0)),('cooking_after_cancel',lambda v:v['cancellations'][0]['after'].update(running_cooks=1)),('moved_camera_published',lambda v:v['camera_rejected'].update(candidate_published=True)),('color_jump',lambda v:v['completed'].update(initial_color_error=.51))]
mutations += [('cook_failure_published',lambda v:v['cook_rejected'].update(candidate_published=True)),('cook_failure_source_removed',lambda v:v['cook_rejected'].update(components=0))]
mutations += [('reused_source_version',lambda v:v['completed'].update(source_version=v['first_handover']['source_version'])),('reset_publication',lambda v:v['samples'][0].update(session_publication=1)),('missing_first_prefix',lambda v:v['first_prefix'].pop()),('wrong_terminal_version',lambda v:v['completed'].update(session_publication=61))]
mutations += [('reused_request_id',lambda v:v['completed'].update(request_id=v['first_handover']['request_id'])),('reused_attempt',lambda v:v['completed'].update(request_attempt=v['first_handover']['request_attempt'])),('wrong_admitted_source',lambda v:v['completed'].update(admitted_source_version=1))]
rejected=[]
for name,change in mutations:
    v=copy.deepcopy(r);change(v)
    try:driver.verify(v)
    except AssertionError:rejected.append(name)
    else:raise AssertionError('accepted '+name)
a.output.write_text(json.dumps({'status':'pass','scope':'Shared-verifier mutations, not independently implemented native review','rejected_corruptions':rejected},indent=2)+'\n');print(len(rejected),'corruptions rejected')
