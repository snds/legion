#!/usr/bin/env python3
"""Shared verifier mutations for current-camera native bounds."""
import argparse,copy,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];s=importlib.util.spec_from_file_location('driver',root/'scripts/verify-scale-morph-current-camera-mcp.py');driver=importlib.util.module_from_spec(s);s.loader.exec_module(driver)
p=argparse.ArgumentParser();p.add_argument('input',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=json.loads(a.input.read_text());assert r['status']=='pass';driver.verify(r)
mutations=[
('wrong_near_bound',lambda v:v['moved']['samples'][40].update(current_near_step_m=999)),
('wrong_global_bound',lambda v:v['fixed']['samples'][40].update(current_global_step_m=999)),
('wrong_near_count',lambda v:v['moved']['samples'][40].update(current_near_triangles=0)),
('wrong_triangle_count',lambda v:v['fixed']['samples'][40].update(current_step_triangles=1)),
('wrong_camera',lambda v:v['moved']['samples'][40].update(current_camera_m=[0,0,0])),
('stale_current_camera',lambda v:[row.update(current_camera_m=driver.core_camera(v['moved']['initial_camera'])) for row in v['moved']['samples']]),
('no_tree_query',lambda v:v['fixed']['samples'][40].update(current_query_nodes=0)),
('node_budget_exceeded',lambda v:v['fixed']['samples'][40].update(current_query_nodes=26536)),
('triangle_budget_exceeded',lambda v:v['fixed']['samples'][40].update(current_query_triangles=400001)),
('too_few_triangle_tests',lambda v:v['fixed']['samples'][40].update(current_query_triangles=0)),
('storage_budget_exceeded',lambda v:v['fixed']['samples'][40].update(step_field_storage_bytes=25000001)),
('invalid_query_time',lambda v:v['fixed']['samples'][40].update(current_query_ms=float('nan'))),
('reference_missing_state',lambda v:v['moved']['reference']['samples'].pop()),
('reference_wrong_index',lambda v:v['moved']['reference']['samples'][40].update(index=39)),
('reference_not_passed',lambda v:v['moved']['reference'].update(status='fail')),
('move_not_recorded',lambda v:v['moved'].update(moved_camera=v['moved']['initial_camera'])),
('renderer_incomplete',lambda v:v['moved']['completed'].update(render_complete=False)),
('camera_not_restored',lambda v:v['moved'].update(camera_preserved=False)),
]
rejected=[]
for name,change in mutations:
 v=copy.deepcopy(r);change(v)
 try:driver.verify(v)
 except AssertionError:rejected.append(name)
 else:raise AssertionError('accepted '+name)
assert not a.output.exists();a.output.write_text(json.dumps({'status':'pass','scope':'Shared verifier and full portable replay, not independent native review','rejected_corruptions':rejected},indent=2)+'\n');print(len(rejected),'corruptions rejected')
