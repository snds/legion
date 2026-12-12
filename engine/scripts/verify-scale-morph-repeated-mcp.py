#!/usr/bin/env python3
"""Two native staged handovers with monotonic session publication versions."""
import argparse,base64,importlib.util,json,time,urllib.error
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('playback',ROOT/'scripts/verify-scale-morph-playback-mcp.py');playback=importlib.util.module_from_spec(s);s.loader.exec_module(playback);bridge=playback.bridge

def verify(r):
    playback.verify(r);playback.verify_render(r)
    c=r['completed'];old=r['source_samples']
    assert c['candidate_published'] and c['reversal_requested'] and c['id']!=c['source_id']
    assert len(old)==c['source_publications']==c['frozen_publication'] and 2<=len(old)<=60
    assert c['retained_vertices']==c['snapshot_vertices']>0 and c['retained_world_witnesses']==4
    assert 0<=c['initial_global_displacement_m']<=.15 and 0<=c['initial_near_displacement_m']<=.005 and 0<=c['initial_color_error']<=.5
    assert c['staged_replacement'] and c['staged_components']==0 and c['components']!=r['before']['components']
    assert c['peak_resident_components']==c['components']+r['first_handover']['components']<=1536 and c['staging_ms']>0 and c['retirement_ms']>=0
    assert c['initial_checked_triangles']==c['candidate_triangles'] and c['initial_near_triangles']>0
    for i,row in enumerate(old):
        assert row['transition']==c['source_id'] and row['index']==i and row['alpha']==i/60
        assert len(row['traces'])==4 and all(t['world_owned'] for t in row['traces'])
    assert old[-1]['published_s']<r['samples'][0]['published_s']
    first=r['first_handover'];second=r['second_interrupted'];prefix=r['first_prefix']
    assert c['request_id']==first['request_id']+1 and c['request_attempt']==first['request_attempt']+1
    assert c['admitted_source_version']==c['source_version'] and first['admitted_source_version']==first['source_version']
    assert first['candidate_published'] and first['id']==c['source_id']!=c['id']
    assert c['source_version']==second['source_version']>first['source_version']>0
    assert prefix==old and prefix[-1]['session_publication']==c['source_version']
    assert [x['session_publication'] for x in prefix]==list(range(first['source_version']+1,c['source_version']+1))
    assert [x['session_publication'] for x in r['samples']]==list(range(c['source_version']+1,c['source_version']+62))
    assert c['session_publication']==c['source_version']+61
    assert r['interrupted']['id']!=first['id']

    if not r['captures']:assert r['render_summary']['represented_publications']==61
    for case in r['cancellations']:
        assert case['after']['worker_finished'] and case['after']['components']==case['after']['ready_states']==case['after']['staged_components']==case['after']['running_cooks']==0
        assert case['after']['published_states']==case['cancel']['published_states'] and case['camera_restored']
    rejected=r['rejected']
    assert rejected['state']=='interrupted-rejected' and rejected['reason']=='Injected handover rejection'
    assert not rejected['candidate_published'] and rejected['id']==rejected['source_id']
    assert rejected['published_states']==rejected['frozen_publication'] and rejected['components']>0
    assert {'replacement-staging','replacement-activating','reversal-playing'}=={x['phase'] for x in r['cancellations']}
    moved=r['camera_rejected'];assert moved['state']=='interrupted-rejected' and 'camera changed' in moved['reason'] and not moved['candidate_published'] and moved['staged_components']==0 and moved['retained_world_witnesses']==4 and r['moved_camera_restored']
    failed=r['cook_rejected'];assert failed['state']=='interrupted-rejected' and failed['reason']=='Staged initial cook failed; source retained' and not failed['candidate_published'] and failed['staged_components']==0 and failed['retained_world_witnesses']==4 and failed['components']>0 and r['cook_camera_restored']
    assert rejected['staged_components']==0
    assert rejected['retained_vertices']>0 and rejected['retained_world_witnesses']==4 and r['rejected_camera_restored']

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--capture-motion',action='store_true');a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'repeated.json';assert not dest.exists()
    c=bridge.module.UnrealMCP();r={'status':'fail','scope':'Two controlled staged handovers to the same destination from actual intermediate surfaces; not general latest-request scheduling or GPU/display FPS','calls':[],'captures':[],'cancellations':[]}
    def call(name,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        start=time.monotonic();v=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':name,'arguments':args or {}}}));r['calls'].append({'name':name,'wall_ms':(time.monotonic()-start)*1000});return v
    def state():
        v=call('GetScaleMorphPlaybackResult');assert 0<=v['ready_states']<=2 and 0<=v['components']<=768 and 0<=v['staged_components']<=768 and v['components']+v['staged_components']<=1536 and v['running_cooks']<=4;return v
    def wait(predicate,limit=115):
        deadline=time.monotonic()+limit
        while True:
            v=state()
            if predicate(v):return v
            assert v['state'] not in ['failed','interrupted-rejected'],v
            assert time.monotonic()<deadline,v
            time.sleep(.004)
    def start():
        assert call('StartScaleMorphPlayback')['state']=='preparing'
        return wait(lambda v:v['state']=='playing' and v['published_states']>=12)
    def cleanup():
        v=call('CancelScaleMorphPlayback');wait(lambda x:x['worker_finished'] and x['components']==x['staged_components']==x['running_cooks']==0,15);return v
    try:
        startup_deadline=time.monotonic()+45
        while True:
            try:
                c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-reversal','version':'1'}});break
            except urllib.error.URLError as error:
                if not isinstance(error.reason,ConnectionRefusedError) or time.monotonic()>=startup_deadline:raise
                time.sleep(1)
        c.request('notifications/initialized',notification=True)
        for n in ['StopScaleGlobe','CancelScaleMorphProbe','CancelScaleMorphCostProbe','CancelScaleMorphPlayback']:call(n)
        camera=call('GetCameraTransform',toolset=bridge.EDITOR);r['before']=start()
        view=call('GetCameraTransform',toolset=bridge.EDITOR);r['interrupted']=call('InterruptScaleMorphPlayback',{'continueReversal':True,'stageReplacement':True})
        deadline=time.monotonic()+115
        while True:
            v=state();assert v['state'] not in ['failed','interrupted-rejected'],v
            if v['state']=='reversal-playing' and v['published_states']>=12 and 'first_handover' not in r:
                r['first_handover']=v;r['second_interrupted']=call('InterruptScaleMorphPlayback',{'continueReversal':True,'stageReplacement':True});r['first_prefix']=[]
                assert r['second_interrupted']['state']=='interrupting'
                for offset in range(0,r['second_interrupted']['frozen_publication'],16):r['first_prefix']+=call('GetScaleMorphPlaybackPage',{'offset':offset,'limit':16})['samples']
                continue
            if v['state']=='completed' and v['render_complete']:break
            assert time.monotonic()<deadline
            if a.capture_motion and v['state']=='reversal-playing' and len(r['captures'])<16:
                capture=call('CaptureViewport',{'captureTransform':view,'annotations':None,'bShowUI':False},bridge.EDITOR);after=state();name=f"motion-{len(r['captures']):03}.png";(a.output/name).write_bytes(base64.b64decode(capture['image']['data'],validate=True));r['captures'].append({'file':name,'id':v['id'],'published_before':v['published_states'],'published_after':after['published_states']})
            time.sleep(.004)
        r['completed']=v;r['samples']=[];r['source_samples']=[];r['render_frames']=[]
        for offset in range(0,61,16):r['samples']+=call('GetScaleMorphPlaybackPage',{'offset':offset,'limit':16})['samples']
        for offset in range(0,v['source_publications'],16):
            page=call('GetScaleMorphInterruptedPage',{'offset':offset,'limit':16});assert page['id']==v['source_id'];r['source_samples']+=page['samples']
        assert 'error' in call('GetScaleMorphInterruptedPage',{'limit':17})
        for offset in range(0,v['render_submissions'],64):r['render_frames']+=call('GetScaleMorphPlaybackRenderPage',{'offset':offset,'limit':64})['frames']
        r['render_summary']=playback.verify_render(r)
        capture=call('CaptureViewport',{'captureTransform':view,'annotations':None,'bShowUI':False},bridge.EDITOR);(a.output/'endpoint.png').write_bytes(base64.b64decode(capture['image']['data'],validate=True))
        r['cleanup']=cleanup();r['camera_preserved']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        for phase in ['replacement-staging','replacement-activating','reversal-playing']:
            start();call('InterruptScaleMorphPlayback',{'continueReversal':True,'stageReplacement':True});observed=wait(lambda v:v['state']==phase and (v['staged_components']>0 if phase!='reversal-playing' else v['published_states']>=8));cancel=cleanup();r['cancellations'].append({'phase':phase,'observed':observed,'cancel':cancel,'after':state(),'camera_restored':call('GetCameraTransform',toolset=bridge.EDITOR)==camera})
        start();call('InterruptScaleMorphPlayback',{'continueReversal':True,'stageReplacement':True});wait(lambda v:v['state']=='replacement-staging' and v['staged_components']>0)
        moved=call('GetCameraTransform',toolset=bridge.EDITOR);moved['location']['x']+=100;call('SetCameraTransform',{'transform':moved},bridge.EDITOR);r['camera_rejected']=wait(lambda v:v['state']=='interrupted-rejected');cleanup();r['moved_camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        start();call('InterruptScaleMorphPlayback',{'continueReversal':True,'rejectHandover':True,'stageReplacement':True});r['rejected']=wait(lambda v:v['state']=='interrupted-rejected');cleanup();r['rejected_camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        start();call('InterruptScaleMorphPlayback',{'continueReversal':True,'stageReplacement':True,'rejectStageCook':True});r['cook_rejected']=wait(lambda v:v['state']=='interrupted-rejected');cleanup();r['cook_camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        verify(r);r['status']='pass';print(json.dumps({'completed':r['completed'],'render_summary':r['render_summary'],'elapsed_ms':r['samples'][-1]['elapsed_ms']}),flush=True)
    finally:
        dest.write_text(json.dumps(r,indent=2)+'\n');c.close()
if __name__=='__main__':main()
