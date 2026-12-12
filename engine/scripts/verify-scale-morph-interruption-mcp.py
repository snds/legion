#!/usr/bin/env python3
"""Native retained-surface interruption preflight; no candidate publication."""
import argparse,base64,importlib.util,json,time,math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('playback',ROOT/'scripts/verify-scale-morph-playback-mcp.py');playback=importlib.util.module_from_spec(s);s.loader.exec_module(playback);bridge=playback.bridge

def verify(r):
    before=r['interrupted'];ready=r['ready'];later=r['held']
    assert ready['state']=='interrupted-ready' and not ready['candidate_published']
    assert 2<=before['frozen_publication']<=60
    assert before['id']==ready['id']==later['id']
    assert before['frozen_publication']==ready['published_states']==later['published_states']
    assert ready['components']==later['components'] and 0<ready['components']<=768
    assert 0<ready['retained_vertices']==ready['snapshot_vertices']<=200000
    assert ready['retained_world_witnesses']==4
    assert 0<ready['candidate_regions']<=768 and 0<ready['candidate_triangles']<=400000
    assert 0<=ready['maximum_ready_states']<=2 and ready['ready_states']==0 and ready['worker_finished']
    assert r['camera_held'] and r['camera_restored'] and r['cleanup']['cleanup_confirmed']
    if 'initial_global_displacement_m' in ready:
        assert 0<=ready['initial_near_displacement_m']<=ready['initial_global_displacement_m']<=.15
        assert ready['initial_near_displacement_m']<=.005 and 0<=ready['initial_color_error']<=.5+1e-9
        assert ready['initial_checked_triangles']==ready['candidate_triangles'] and 0<ready['initial_near_triangles']<=ready['initial_checked_triangles']
        location=r['interruption_camera']['location'];camera=[location['x']/100,location['y']/100,location['z']/100+6371000]
        assert math.dist(ready['initial_camera_m'],camera)<1e-7
    if 'rejected' in r:
        failed=r['rejected'];assert failed['state']=='interrupted-rejected' and not failed['candidate_published']
        assert failed['reason']=='Injected candidate preparation rejection'
        assert failed['published_states']==failed['frozen_publication'] and failed['retained_vertices']>0
        assert failed['retained_world_witnesses']==4 and failed['components']>0 and failed['worker_finished']
        assert r['rejected_camera_restored']
    for c in r['cancellations']:
        assert c['cancel']['state']=='cancelled' and c['after']['components']==0 and c['after']['worker_finished']
        assert c['after']['published_states']==c['cancel']['published_states'] and c['camera_restored']

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'interruption.json';assert not dest.exists()
    c=bridge.module.UnrealMCP();r={'status':'fail','scope':'Native retained-surface interruption and portable candidate preparation; candidate is not published','calls':[],'cancellations':[]}
    def call(name,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        start=time.monotonic();v=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':name,'arguments':args or {}}}));r['calls'].append({'name':name,'wall_ms':(time.monotonic()-start)*1000});return v
    def state():return call('GetScaleMorphPlaybackResult')
    def wait(predicate,limit=115):
        until=time.monotonic()+limit
        while True:
            v=state()
            if predicate(v):return v
            assert v['state'] not in ['failed','interrupted-rejected'],v
            assert time.monotonic()<until,v
            time.sleep(.005)
    def start_intermediate():
        assert call('StartScaleMorphPlayback')['state']=='preparing'
        return wait(lambda v:v['state']=='playing' and v['published_states']>=12)
    def cleanup():
        v=call('CancelScaleMorphPlayback');wait(lambda x:x['worker_finished'] and x['components']==0,15);return v
    try:
        c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-interruption-preflight','version':'1'}});c.request('notifications/initialized',notification=True)
        for name in ['StopScaleGlobe','CancelScaleMorphProbe','CancelScaleMorphCostProbe','CancelScaleMorphPlayback']:call(name)
        camera=call('GetCameraTransform',toolset=bridge.EDITOR)
        assert 'error' in call('InterruptScaleMorphPlayback')
        r['before']=start_intermediate();view=call('GetCameraTransform',toolset=bridge.EDITOR)
        r['interruption_camera']=view;r['interrupted']=call('InterruptScaleMorphPlayback');assert r['interrupted']['state']=='interrupting'
        r['ready']=wait(lambda v:v['state']=='interrupted-ready');assert 'error' in call('InterruptScaleMorphPlayback')
        for name in ['StartScaleMorphPlayback','StartScaleGlobe','StartScaleMorphProbe','StartScaleMorphCostProbe']:assert 'error' in call(name)
        capture=call('CaptureViewport',{'captureTransform':view,'annotations':None,'bShowUI':False},bridge.EDITOR)
        image=base64.b64decode(capture['image']['data'],validate=True);assert image.startswith(b'\x89PNG');(a.output/'retained.png').write_bytes(image)
        r['held']=state();r['camera_held']=call('GetCameraTransform',toolset=bridge.EDITOR)==view
        r['cleanup']=cleanup();r['camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        for phase in ['after-interrupt','during-preparation']:
            start_intermediate();interrupted=call('InterruptScaleMorphPlayback')
            observed=interrupted if phase=='after-interrupt' else wait(lambda v:v['state']=='interrupted-preparing')
            cancelled=cleanup();after=state()
            r['cancellations'].append({'phase':phase,'observed':observed,'cancel':cancelled,'after':after,'camera_restored':call('GetCameraTransform',toolset=bridge.EDITOR)==camera})
        start_intermediate();call('InterruptScaleMorphPlayback',{'rejectCandidate':True})
        r['rejected']=wait(lambda v:v['state']=='interrupted-rejected');cleanup()
        r['rejected_camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        verify(r);r['status']='pass';print(json.dumps({'state':r['ready'],'cancellation_checks':len(r['cancellations'])}),flush=True)
    finally:
        dest.write_text(json.dumps(r,indent=2)+'\n');c.close()
if __name__=='__main__':main()
