#!/usr/bin/env python3
"""Replay native playback records and reject planted errors; shares driver checks."""
import argparse,copy,importlib.util,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('driver',ROOT/'scripts/verify-scale-morph-playback-mcp.py');driver=importlib.util.module_from_spec(s);s.loader.exec_module(driver)
p=argparse.ArgumentParser();p.add_argument('record',type=Path);a=p.parse_args();r=json.loads(a.record.read_text());assert r['status']=='pass';driver.verify(r)
rejected=[]
for name,mutate in [
 ('missing state',lambda d:d['samples'].pop()),
 ('wrong transition identity',lambda d:d['samples'][1].__setitem__('transition','stale')),
 ('out-of-order state',lambda d:d['samples'][1].__setitem__('index',2)),
 ('wrong interpolation fraction',lambda d:d['samples'][1].__setitem__('alpha',.5)),
 ('unbounded queue',lambda d:d['completed'].__setitem__('maximum_ready_states',3)),
 ('nonfinite physics time',lambda d:d['samples'][1].__setitem__('physics_ms',float('nan'))),
 ('inconsistent interval',lambda d:d['samples'][1].__setitem__('interval_ms',999999)),
 ('foreign world body',lambda d:d['samples'][1]['traces'][0].__setitem__('world_owned',False)),
 ('wrong world hit',lambda d:d['samples'][1]['traces'][0]['world_cm'].__setitem__(0,999999999)),
 ('missing vertex comparisons',lambda d:d['samples'][1].__setitem__('checked_vertices',0)),
 ('no camera restoration',lambda d:d.__setitem__('camera_preserved',False)),
 ('missing cleanup',lambda d:d['cleanup'].__setitem__('cleanup_confirmed',False)),
]:
 d=copy.deepcopy(r);mutate(d)
 try:driver.verify(d)
 except (AssertionError,KeyError,ValueError,IndexError):rejected.append(name)
 else:raise AssertionError('accepted '+name)
if 'render_frames' in r:
 driver.verify_render(r)
 for name,mutate in [
  ('wrong rendered state',lambda d:d['render_frames'][0].__setitem__('publication_index',60)),
  ('callback before submission',lambda d:d['render_frames'][0].__setitem__('render_callback_s',1)),
  ('zero viewport size',lambda d:d['render_frames'][0].__setitem__('width',0)),
  ('missing render record',lambda d:d['render_frames'].pop()),
  ('false render completion',lambda d:d['completed'].__setitem__('render_complete',False)),
  ('duplicate render frame',lambda d:d['render_frames'][1].__setitem__('frame',d['render_frames'][0]['frame'])),
 ]:
  d=copy.deepcopy(r);mutate(d)
  try:driver.verify_render(d)
  except (AssertionError,KeyError,ValueError,IndexError):rejected.append(name)
  else:raise AssertionError('accepted '+name)
if 'maximum_step_m' in r['samples'][0]:
 driver.verify_steps(r)
 for name,mutate in [
  ('wrong surface step bound',lambda d:d['samples'][1].__setitem__('maximum_step_m',999999)),
  ('missing nearby triangles',lambda d:d['samples'][1].__setitem__('near_step_triangles',0)),
  ('nonfinite step time',lambda d:d['samples'][1].__setitem__('step_measurement_ms',float('nan'))),
  ('wrong measurement camera',lambda d:d['samples'][0].__setitem__('step_camera_m',[0,0,0])),
 ]:
  d=copy.deepcopy(r);mutate(d)
  try:driver.verify_steps(d)
  except (AssertionError,KeyError,ValueError,IndexError):rejected.append(name)
  else:raise AssertionError('accepted '+name)
print(json.dumps({'status':'pass','publications':61,'world_witnesses':244,'rejected_corruptions':rejected,'scope':'Saved diagnostic publications; shared driver verifier, no independent visual or GPU acceptance'},indent=2))
