#!/usr/bin/env python3
"""Shared-verifier mutations for native coalescing; not independent review."""
import argparse,copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];s=importlib.util.spec_from_file_location('driver',root/'scripts/verify-scale-morph-queued-mcp.py');driver=importlib.util.module_from_spec(s);s.loader.exec_module(driver)
p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=json.loads(a.input.read_text());assert r['status']=='pass';driver.verify(r)
mutations=[
('middle_published',lambda v:v['coalesced']['completed'].update(request_id=2)),
('extra_admission',lambda v:v['coalesced']['completed'].update(request_attempt=3)),
('waiting_not_latest',lambda v:v['coalesced']['waiting_latest'].update(pending_request_id=2)),
('active_starved',lambda v:v['coalesced']['waiting_middle'].update(active_request_id=2)),
('incomplete_first_transition',lambda v:v['coalesced']['source_samples'].pop()),
('wrong_source_request',lambda v:v['coalesced']['completed'].update(source_request_id=0)),
('reset_global_version',lambda v:v['coalesced']['samples'][0].update(session_publication=1)),
('wrong_published_request',lambda v:v['coalesced']['samples'][30].update(request_id=2)),
('wrong_admitted_source',lambda v:v['coalesced']['completed'].update(admitted_source_version=1)),
('lost_collision',lambda v:v['coalesced']['samples'][30]['traces'][0].update(world_owned=False)),
('remaining_staged',lambda v:v['coalesced']['completed'].update(staged_components=1)),
('resident_budget',lambda v:v['coalesced']['completed'].update(peak_resident_components=1537)),
('renderer_missing',lambda v:v['coalesced']['completed'].update(render_complete=False)),
('failure_owns_source',lambda v:v['failed_then_latest']['completed'].update(source_request_id=1)),
('lost_failure',lambda v:v['failed_then_latest']['completed'].update(last_rejected_request_id=0)),
('wrong_failure_source',lambda v:v['failed_then_latest']['completed'].update(last_rejected_source_version=1)),
('busy_retry',lambda v:v['failed_then_latest']['completed'].update(request_retry_required=True)),
('cancel_active_slot',lambda v:v['cancelled']['after'].update(active_request_id=1)),
('cancel_waiting_slot',lambda v:v['cancelled']['after'].update(pending_request_id=2)),
('cancel_cook_not_drained',lambda v:v['cancelled']['after'].update(running_cooks=1)),
('late_cancel_publication',lambda v:v['cancelled']['after'].update(session_publication=999)),
('accepted_bad_input',lambda v:v.update(invalid_inputs_rejected=2)),
]
mutations += [('stale_target',lambda v:v['coalesced']['completed'].update(prepared_target_camera_m=v['coalesced']['first_queued']['pending_camera_m'])),('wrong_admitted_camera',lambda v:v['coalesced']['completed'].update(admitted_camera_m=v['coalesced']['waiting_middle']['pending_camera_m']))]
rejected=[]
for name,change in mutations:
 v=copy.deepcopy(r);change(v)
 try:driver.verify(v)
 except AssertionError:rejected.append(name)
 else:raise AssertionError('accepted '+name)
a.output.write_text(json.dumps({'status':'pass','scope':'Shared-verifier mutations, not independent native review','rejected_corruptions':rejected},indent=2)+'\n');print(len(rejected),'corruptions rejected')
