#!/usr/bin/env python3
"""Native latest-waiting admission; fixed camera, diagnostic destinations only."""
import argparse,importlib.util,json,time,urllib.error
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('playback',ROOT/'scripts/verify-scale-morph-playback-mcp.py');playback=importlib.util.module_from_spec(s);s.loader.exec_module(playback);bridge=playback.bridge

def verify_run(r,failed=False):
    playback.verify(r);playback.verify_render(r);c=r['completed'];rows=r['source_samples']
    assert c['candidate_published'] and c['displayed_request_id']==c['request_id'] and c['pending_request_id']==c['active_request_id']==0
    assert not c['request_retry_required'] and c['admitted_source_version']==c['source_version']
    assert c['source_version']==rows[-1]['session_publication'] and len(rows)==c['source_publications']==c['frozen_publication']
    assert [x['session_publication'] for x in r['samples']]==list(range(c['source_version']+1,c['source_version']+62))
    assert all(x['request_id']==c['request_id'] for x in r['samples']) and c['session_publication']==c['source_version']+61
    assert 0<c['peak_resident_components']<=1536 and c['staged_components']==0 and c['retained_world_witnesses']==4
    assert 0<=c['initial_global_displacement_m']<=.15 and 0<=c['initial_near_displacement_m']<=.005 and 0<=c['initial_color_error']<=.5
    assert r['render_summary']['represented_publications']==61
    for i,row in enumerate(rows):
        assert row['index']==i and row['transition']==c['source_id'] and row['request_id']==c['source_request_id']
        assert len(row['traces'])==4 and all(t['world_owned'] for t in row['traces'])
    if failed:
        assert c['request_id']==c['request_attempt']==2 and c['source_request_id']==0
        assert c['last_rejected_request_id']==1 and c['last_rejected_source_version']==c['source_version']
        assert c['last_rejection_reason']=='Staged initial cook failed; source retained'
    else:
        assert c['request_id']==3 and c['request_attempt']==2 and c['source_request_id']==1
        assert len(rows)==61 and rows[-1]['alpha']==1 and c['last_rejected_request_id']==0
        assert c['admitted_camera_m']==c['prepared_target_camera_m']==r['waiting_latest']['pending_camera_m']
        assert len({tuple(r[k]['pending_camera_m']) for k in ['first_queued','waiting_middle','waiting_latest']})==3
        assert r['waiting_middle']['pending_request_id']==2 and r['waiting_latest']['pending_request_id']==3
        assert r['waiting_middle']['active_request_id']==r['waiting_latest']['active_request_id']==1

def verify(r):
    verify_run(r['coalesced']);verify_run(r['failed_then_latest'],True)
    c=r['cancelled'];assert c['after']['worker_finished'] and c['after']['components']==c['after']['staged_components']==c['after']['ready_states']==c['after']['running_cooks']==c['after']['active_request_id']==c['after']['pending_request_id']==0
    assert c['queued']['active_request_id']==1 and c['queued']['pending_request_id']==2
    assert c['after']['session_publication']==c['cancel']['session_publication'] and c['camera_restored'] and r['invalid_inputs_rejected']==3

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'queued.json';assert not dest.exists()
    c=bridge.module.UnrealMCP();r={'status':'fail','scope':'Fixed-camera latest-waiting native diagnostic, not moving-camera traversal or GPU/display FPS','calls':[]}
    def call(name,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        start=time.monotonic();v=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':name,'arguments':args or {}}}));r['calls'].append({'name':name,'wall_ms':(time.monotonic()-start)*1000});return v
    def state():
        v=call('GetScaleMorphPlaybackResult');assert 0<=v['ready_states']<=2 and 0<=v['components']<=768 and 0<=v['staged_components']<=768 and v['components']+v['staged_components']<=1536 and v['running_cooks']<=4;return v
    def wait(predicate,allow_rejected=False):
        end=time.monotonic()+115
        while True:
            v=state()
            if predicate(v):return v
            assert v['state']!='failed' and (allow_rejected or v['state']!='interrupted-rejected'),v
            assert time.monotonic()<end,v
            time.sleep(.004)
    def start():
        assert call('StartScaleMorphPlayback')['state']=='preparing';return wait(lambda v:v['state']=='playing' and v['published_states']>=12)
    def cleanup():
        v=call('CancelScaleMorphPlayback');wait(lambda x:x['worker_finished'] and x['components']==x['staged_components']==x['running_cooks']==x['active_request_id']==x['pending_request_id']==0);return v
    def queue(lat=89.75,lon=40):return call('QueueScaleMorphDestination',{'latitude':lat,'longitude':lon,'aboveSurfaceM':500})
    def collect(d,allow_rejected=False):
        v=wait(lambda v:v['state']=='completed' and v['render_complete'] and v['pending_request_id']==0,allow_rejected);d['completed']=v;d['samples']=[];d['source_samples']=[];d['render_frames']=[]
        for offset in range(0,61,16):d['samples']+=call('GetScaleMorphPlaybackPage',{'offset':offset,'limit':16})['samples']
        for offset in range(0,v['source_publications'],16):d['source_samples']+=call('GetScaleMorphInterruptedPage',{'offset':offset,'limit':16})['samples']
        for offset in range(0,v['render_submissions'],64):d['render_frames']+=call('GetScaleMorphPlaybackRenderPage',{'offset':offset,'limit':64})['frames']
        d['render_summary']=playback.verify_render(d);d['cleanup']=cleanup();d['camera_preserved']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
    try:
        end=time.monotonic()+45
        while True:
            try:c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-native-queue','version':'1'}});break
            except urllib.error.URLError as error:
                if not isinstance(error.reason,ConnectionRefusedError) or time.monotonic()>=end:raise
                time.sleep(1)
        c.request('notifications/initialized',notification=True)
        for n in ['StopScaleGlobe','CancelScaleMorphProbe','CancelScaleMorphCostProbe','CancelScaleMorphPlayback']:call(n)
        camera=call('GetCameraTransform',toolset=bridge.EDITOR);start();r['invalid_inputs_rejected']=0
        for args in [{'latitude':91},{'longitude':181},{'aboveSurfaceM':9}]:assert 'error' in call('QueueScaleMorphDestination',args);r['invalid_inputs_rejected']+=1
        d=r['coalesced']={};d['first_queued']=queue();wait(lambda v:v['state']=='replacement-staging' and v['staged_components']>0)
        d['waiting_middle']=queue(89.65,80);d['waiting_latest']=queue(89.7,60);collect(d)
        start();call('InterruptScaleMorphPlayback',{'continueReversal':True,'stageReplacement':True,'rejectStageCook':True})
        # Queue while the admitted worker is preparing, before its staged cook can fail.
        wait(lambda v:v['state']=='interrupted-preparing' and v['active_request_id']==1);d=r['failed_then_latest']={};d['waiting']=queue();collect(d,True)
        start();queue();wait(lambda v:v['state']=='replacement-staging' and v['staged_components']>0);queued=queue(89.7,60);cancel=cleanup();r['cancelled']={'queued':queued,'cancel':cancel,'after':state(),'camera_restored':call('GetCameraTransform',toolset=bridge.EDITOR)==camera}
        verify(r);r['status']='pass';print(json.dumps({k:{'completed':r[k]['completed'],'render_summary':r[k]['render_summary']} for k in ['coalesced','failed_then_latest']}),flush=True)
    finally:dest.write_text(json.dumps(r,indent=2)+'\n');c.close()
if __name__=='__main__':main()
