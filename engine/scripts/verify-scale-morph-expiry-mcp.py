#!/usr/bin/env python3
"""Real-time diagnostic expiry: retain surface, reject late admission."""
import argparse,importlib.util,json,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];s=importlib.util.spec_from_file_location('bridge',ROOT/'scripts/verify-global-mcp.py');bridge=importlib.util.module_from_spec(s);s.loader.exec_module(bridge)
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'expiry.json';assert not dest.exists();c=bridge.module.UnrealMCP();r={'status':'fail','scope':'Real 120-second expiry of a completed fixed-camera diagnostic; no near-deadline race injection','samples':[]}
def call(name,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):return bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':name,'arguments':args or {}}}))
try:
 c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-expiry','version':'1'}});c.request('notifications/initialized',notification=True)
 for n in ['StopScaleGlobe','CancelScaleMorphProbe','CancelScaleMorphCostProbe','CancelScaleMorphPlayback']:call(n)
 camera=call('GetCameraTransform',toolset=bridge.EDITOR);started=time.monotonic();assert call('StartScaleMorphPlayback')['state']=='preparing'
 while time.monotonic()-started<122:
  v=call('GetScaleMorphPlaybackResult');assert v['state']!='failed',v;r['samples'].append({'elapsed_s':time.monotonic()-started,'state':v['state'],'session_publication':v['session_publication']});time.sleep(1)
 r['before']=call('GetScaleMorphPlaybackResult');assert r['before']['state']=='completed' and r['before']['session_publication']==61
 for name,args in [('QueueScaleMorphDestination',{}),('InterruptScaleMorphPlayback',{'continueReversal':True})]:
  v=call(name,args);assert 'deadline expired' in v['error'];r[name]=v
 time.sleep(.1);r['after']=call('GetScaleMorphPlaybackResult');assert r['after']['session_publication']==r['before']['session_publication'] and r['after']['components']==r['before']['components']>0 and r['after']['pending_request_id']==r['after']['active_request_id']==0
 r['cleanup']=call('CancelScaleMorphPlayback');r['camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera;assert r['cleanup']['cleanup_confirmed'] and r['camera_restored'];r['status']='pass';print('Real diagnostic expiry passes; late admission rejected and complete source retained.')
finally:dest.write_text(json.dumps(r,indent=2)+'\n');c.close()
