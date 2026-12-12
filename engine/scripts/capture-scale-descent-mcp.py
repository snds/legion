#!/usr/bin/env python3
"""Separate visual checkpoint run; deliberately excluded from timing results."""
import base64,hashlib,importlib.util,json,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('bridge',ROOT/'scripts/verify-global-mcp.py');b=importlib.util.module_from_spec(spec);spec.loader.exec_module(b)
p=ROOT/'evidence/phase-6/flight';c=b.module.UnrealMCP()
def call(n,a=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
 return b.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':n,'arguments':a or {}}}))
try:
 c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-visual-flight','version':'1'}});c.request('notifications/initialized',notification=True)
 assert 'error' in call('StartScaleFlight',{'route':'invalid','durationSeconds':20})
 assert 'error' in call('StartScaleFlight',{'route':'descent','durationSeconds':0})
 assert 'error' not in call('StartScaleFlight',{'route':'descent','durationSeconds':20})
 assert 'error' in call('StartScaleFlight',{'route':'edge','durationSeconds':20})
 deadline=time.monotonic()+18
 while call('GetScaleGlobeStatus')['flight_state']=='warming':
  assert time.monotonic()<deadline;time.sleep(.2)
 start=time.monotonic();report={'excluded_from_fps':True,'captures':[],'invalid_and_overlapping_flight_rejections':3}
 for index in range(6):
  delay=start+index*4-time.monotonic()
  if delay>0:time.sleep(delay)
  camera=call('GetCameraTransform',toolset=b.EDITOR)
  value=call('CaptureViewport',{'captureTransform':camera,'annotations':None,'bShowUI':False},b.EDITOR)
  raw=base64.b64decode(value['image']['data']);name=f'descent-{index:02}.png';(p/name).write_bytes(raw)
  report['captures'].append({'file':name,'elapsed_s':time.monotonic()-start,'requested_camera':camera,'sha256':hashlib.sha256(raw).hexdigest()})
 report['final_state']=call('GetScaleGlobeStatus')
 (p/'visual-descent.json').write_text(json.dumps(report,indent=2)+'\n')
 print('Six native descent checkpoints captured; separate from FPS runs.')
finally:c.close()
