#!/usr/bin/env python3
"""Shared verifier mutations for bounded recovery; not independent review."""
import argparse,copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];s=importlib.util.spec_from_file_location('driver',root/'scripts/verify-scale-morph-recovery-mcp.py');driver=importlib.util.module_from_spec(s);s.loader.exec_module(driver)
p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=json.loads(a.input.read_text());assert r['status']=='pass';driver.verify(r)
mutations=[
('mode_not_enabled',lambda v:v['same_request']['completed'].update(automatic_capacity_recovery=False)),
('retirement_repeated',lambda v:v['same_request']['completed'].update(recovery_attempts=2)),
('wrong_recovery_source',lambda v:v['same_request']['completed'].update(recovery_source_version=1)),
('recovery_request_lost',lambda v:v['same_request']['completed'].update(recovery_request_id=3)),
('failure_not_recorded',lambda v:v['same_request']['completed'].update(last_rejected_request_id=0)),
('request_identity_replaced',lambda v:v['same_request']['completed'].update(request_id=3)),
('attempt_identity_reused',lambda v:v['same_request']['completed'].update(request_attempt=2)),
('compact_version_reused',lambda v:v['same_request']['completed']['compact_publication'].update(session_publication=1)),
('compact_wrong_owner',lambda v:v['same_request']['completed']['compact_publication'].update(request_id=2)),
('source_not_compact',lambda v:v['same_request']['completed'].update(snapshot_vertices=85109)),
('resumed_wrong_version',lambda v:v['same_request']['completed'].update(admitted_source_version=1)),
('resumed_version_reset',lambda v:v['same_request']['samples'][0].update(session_publication=1)),
('resumed_wrong_owner',lambda v:v['same_request']['samples'][0].update(request_id=1)),
('stale_waiting_target',lambda v:v['newest_waiting']['completed'].update(prepared_target_camera_m=v['newest_waiting']['middle']['pending_camera_m'])),
('middle_request_selected',lambda v:v['newest_waiting']['completed'].update(request_id=3)),
('capacity_limit_raised',lambda v:v['same_request']['completed'].update(candidate_regions=769)),
('resident_limit_raised',lambda v:v['same_request']['completed'].update(peak_resident_components=1537)),
('failed_cook_published',lambda v:v['failed_recovery']['rejected'].update(session_publication=999)),
('failed_source_not_retained',lambda v:v['failed_recovery']['rejected'].update(retained_vertices=0)),
('busy_retry',lambda v:v['failed_recovery']['held'].update(request_attempt=3)),
('same_source_retired_again',lambda v:v['failed_recovery']['held_again'].update(recovery_attempts=2)),
('failure_lost_pending',lambda v:v['failed_recovery']['rejected_again'].update(pending_request_id=0)),
('new_request_inherits_retry_failure',lambda v:v['failed_recovery']['completed'].update(request_attempt=3)),
('cancel_pending_not_drained',lambda v:v['cancelled']['after'].update(pending_request_id=3)),
('cancel_worker_not_drained',lambda v:v['cancelled']['after'].update(worker_finished=False)),
('cancel_late_publication',lambda v:v['cancelled']['after'].update(session_publication=999)),
]
rejected=[]
for name,change in mutations:
 v=copy.deepcopy(r);change(v)
 try:driver.verify(v)
 except AssertionError:rejected.append(name)
 else:raise AssertionError('accepted '+name)
assert not a.output.exists();a.output.write_text(json.dumps({'status':'pass','scope':'Shared-verifier mutations, not independent native review','rejected_corruptions':rejected},indent=2)+'\n');print(len(rejected),'corruptions rejected')
