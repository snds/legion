#!/usr/bin/env python3
"""Shared-verifier compact publication mutations, not independent review."""
import argparse,copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];s=importlib.util.spec_from_file_location('driver',root/'scripts/verify-scale-morph-compact-mcp.py');driver=importlib.util.module_from_spec(s);s.loader.exec_module(driver)
p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=json.loads(a.input.read_text());assert r['status']=='pass';driver.verify(r)
mutations=[
('missing_capacity_failure',lambda v:v['capacity_rejected'].update(state='completed')),
('failed_source_changed',lambda v:v['capacity_rejected'].update(session_publication=999)),
('wrong_compact_size',lambda v:v['compact'].update(components=573)),
('extra_animation_frame',lambda v:v['compact'].update(published_states=62)),
('wrong_publication_kind',lambda v:v['compact']['compact_publication'].update(kind='morph')),
('old_source_version',lambda v:v['compact']['compact_publication'].update(source_version=1)),
('version_not_advanced',lambda v:v['compact']['compact_publication'].update(session_publication=v['before']['session_publication'])),
('wrong_compact_request',lambda v:v['compact']['compact_publication'].update(request_id=2)),
('missing_vertex_checks',lambda v:v['compact']['compact_publication'].update(checked_vertices=1)),
('collision_lost',lambda v:v['compact']['compact_publication']['traces'][0].update(world_owned=False)),
('no_renderer_callback',lambda v:v['compact'].update(compact_render_complete=False)),
('old_batch_not_removed',lambda v:v['compact'].update(staged_components=1)),
('resident_limit_exceeded',lambda v:v['compact'].update(peak_resident_components=1537)),
('near_bound_exceeded',lambda v:v['compact'].update(compact_near_m=.006)),
('color_bound_exceeded',lambda v:v['compact'].update(compact_color_error=.6)),
('no_near_witnesses',lambda v:v['compact'].update(compact_near_triangles=0)),
('transition_evidence_replaced',lambda v:v['after_compact_samples'].pop()),
('cook_failure_published',lambda v:v['cook_rejected'].update(session_publication=999)),
('handover_source_lost',lambda v:v['handover_rejected'].update(retained_world_witnesses=0)),
('resumed_obsolete_source',lambda v:v['resumed']['completed'].update(admitted_source_version=1)),
('resumed_uncompacted_geometry',lambda v:v['resumed']['completed'].update(snapshot_vertices=85109)),
('reset_resumed_version',lambda v:v['resumed']['samples'][0].update(session_publication=1)),
('cancellation_late_publish',lambda v:v['cancellations'][0]['after'].update(session_publication=999)),
('cancellation_undrained_cook',lambda v:v['cancellations'][1]['after'].update(running_cooks=1)),
('camera_change_published',lambda v:v['camera_rejected'].update(session_publication=999)),
('early_compaction_accepted',lambda v:v.update(early_rejected=False)),
('duplicate_compaction_accepted',lambda v:v.update(duplicate_rejected=False)),
]
rejected=[]
for name,change in mutations:
 v=copy.deepcopy(r);change(v)
 try:driver.verify(v)
 except AssertionError:rejected.append(name)
 else:raise AssertionError('accepted '+name)
assert not a.output.exists();a.output.write_text(json.dumps({'status':'pass','scope':'Shared-verifier mutations, not independent native review','rejected_corruptions':rejected},indent=2)+'\n');print(len(rejected),'corruptions rejected')
