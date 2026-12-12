#!/usr/bin/env python3
"""One native compact endpoint publication, then distant capacity recovery."""
import argparse,base64,importlib.util,json,time,urllib.error
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('playback',ROOT/'scripts/verify-scale-morph-playback-mcp.py');playback=importlib.util.module_from_spec(s);s.loader.exec_module(playback);bridge=playback.bridge

def verify(r):
    before=r['before'];compact=r['compact'];event=compact['compact_publication'];failed=r['capacity_rejected']
    assert before['published_states']==compact['published_states']==61 and before['components']==573 and compact['components']==384
    assert failed['state']=='interrupted-rejected' and 'region budget' in failed['reason'] and failed['session_publication']==before['session_publication']
    assert failed['retained_vertices']>0 and failed['retained_world_witnesses']==4
    assert event['kind']=='compact-endpoint' and event['source_version']==before['session_publication'] and event['session_publication']==event['source_version']+1==compact['session_publication']
    assert event['request_id']==compact['displayed_request_id']==before['displayed_request_id']==1 and event['checked_vertices']==56976
    assert event['index']==60 and event['alpha']==1 and len(event['traces'])==4 and all(t['world_owned'] for t in event['traces'])
    assert compact['compact_render_complete'] and compact['staged_components']==0 and 0<compact['peak_resident_components']<=1536
    assert compact['compact_triangles']==148736 and compact['compact_near_triangles']>0
    assert 0<=compact['compact_global_m']<=.15 and 0<=compact['compact_near_m']<=.005 and 0<=compact['compact_color_error']<=.5
    assert r['before_samples']==r['after_compact_samples'] and len(r['before_samples'])==61
    for name in ['cook_rejected','handover_rejected']:
        v=r[name];assert v['state']=='compact-rejected' and v['session_publication']==before['session_publication'] and v['components']==573 and v['staged_components']==0
        assert 'compact_publication' not in v and v['retained_vertices']==85109 and v['retained_world_witnesses']==4
    resumed=r['resumed'];c=resumed['completed'];assert c['admitted_source_version']==compact['session_publication'] and c['snapshot_vertices']==56976 and c['candidate_regions']==663
    assert c['request_id']==3 and c['source_request_id']==1 and c['session_publication']==compact['session_publication']+61
    assert [x['session_publication'] for x in resumed['samples']]==list(range(compact['session_publication']+1,compact['session_publication']+62))
    playback.verify(resumed);playback.verify_render(resumed)
    assert r['early_rejected'] and r['duplicate_rejected'] and r['camera_preserved']
    for x in r['cancellations']:
        v=x['after'];assert v['state']=='cancelled' and v['worker_finished'] and v['components']==v['staged_components']==v['ready_states']==v['running_cooks']==v['active_request_id']==v['pending_request_id']==0
        assert v['session_publication']==x['cancel']['session_publication'] and x['camera_restored']
    v=r['camera_rejected'];assert v['state']=='compact-rejected' and v['session_publication']==v['source_version'] and v['retained_world_witnesses']==4 and r['moved_camera_restored']

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--capture',action='store_true');a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'compact.json';assert not dest.exists()
    c=bridge.module.UnrealMCP();r={'status':'fail','scope':'Fixed-camera explicit native endpoint retirement and new distant request; not automatic live recovery or visual acceptance','calls':[],'cancellations':[]}
    def call(name,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        started=time.monotonic();v=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':name,'arguments':args or {}}}));r['calls'].append({'name':name,'wall_ms':(time.monotonic()-started)*1000});return v
    def state():
        v=call('GetScaleMorphPlaybackResult');assert 0<=v['ready_states']<=2 and 0<=v['components']<=768 and 0<=v['staged_components']<=768 and v['components']+v['staged_components']<=1536 and v['running_cooks']<=4;return v
    def wait(predicate):
        end=time.monotonic()+110
        while True:
            v=state()
            if predicate(v):return v
            assert v['state']!='failed',v
            assert time.monotonic()<end,v
            time.sleep(.004)
    def queue(lat=89.75,lon=40):return call('QueueScaleMorphDestination',{'latitude':lat,'longitude':lon,'aboveSurfaceM':500})
    def capture(name):
        if not a.capture:return
        view=call('GetCameraTransform',toolset=bridge.EDITOR);image=call('CaptureViewport',{'captureTransform':view,'annotations':None,'bShowUI':False},bridge.EDITOR);(a.output/name).write_bytes(base64.b64decode(image['image']['data'],validate=True))
    def pages():
        rows=[]
        for offset in range(0,61,16):rows+=call('GetScaleMorphPlaybackPage',{'offset':offset,'limit':16})['samples']
        return rows
    def start():
        assert call('StartScaleMorphPlayback')['state']=='preparing';wait(lambda v:v['state']=='playing' and v['published_states']>=12)
    def completed():return wait(lambda v:v['state']=='completed' and v['render_complete'] and v['worker_finished'] and v['pending_request_id']==0)
    def cleanup():
        v=call('CancelScaleMorphPlayback');wait(lambda x:x['worker_finished'] and x['components']==x['staged_components']==x['running_cooks']==x['active_request_id']==x['pending_request_id']==0);return v
    try:
        end=time.monotonic()+45
        while True:
            try:c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-native-compact','version':'1'}});break
            except urllib.error.URLError as error:
                if not isinstance(error.reason,ConnectionRefusedError) or time.monotonic()>=end:raise
                time.sleep(1)
        c.request('notifications/initialized',notification=True)
        for n in ['StopScaleGlobe','CancelScaleMorphProbe','CancelScaleMorphCostProbe','CancelScaleMorphPlayback']:call(n)
        camera=call('GetCameraTransform',toolset=bridge.EDITOR)
        start();r['early_rejected']='error' in call('RetireScaleMorphEndpoint');queue();r['before']=completed();r['before_samples']=pages();capture('retained-endpoint.png')
        queue(48,-23);r['capacity_rejected']=wait(lambda v:v['state']=='interrupted-rejected' and v['worker_finished'] and v['active_request_id']==0)
        for name,args in [('cook_rejected',{'rejectCook':True}),('handover_rejected',{'rejectHandover':True})]:
            assert call('RetireScaleMorphEndpoint',args)['state']=='compact-preparing';r[name]=wait(lambda v:v['state']=='compact-rejected' and v['worker_finished'] and v['running_cooks']==0)
        assert call('RetireScaleMorphEndpoint')['state']=='compact-preparing';r['compact']=wait(lambda v:v['state']=='completed' and v.get('compact_render_complete',False));r['after_compact_samples']=pages();capture('compact-endpoint.png');r['duplicate_rejected']='error' in call('RetireScaleMorphEndpoint')
        queue(48,-23);d=r['resumed']={};d['completed']=completed();d['samples']=pages();d['render_frames']=[]
        for offset in range(0,d['completed']['render_submissions'],64):d['render_frames']+=call('GetScaleMorphPlaybackRenderPage',{'offset':offset,'limit':64})['frames']
        d['render_summary']=playback.verify_render(d);capture('resumed-endpoint.png');d['cleanup']=cleanup();d['camera_preserved']=r['camera_preserved']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        for phase in ['compact-preparing','replacement-staging','replacement-activating']:
            start();completed();observed=call('RetireScaleMorphEndpoint')
            if phase!='compact-preparing':observed=wait(lambda v:v['state']==phase and v['staged_components']>0)
            cancel=cleanup();r['cancellations'].append({'phase':phase,'observed':observed,'cancel':cancel,'after':state(),'camera_restored':call('GetCameraTransform',toolset=bridge.EDITOR)==camera})
        start();completed();call('RetireScaleMorphEndpoint');wait(lambda v:v['state']=='replacement-staging' and v['staged_components']>0)
        moved=call('GetCameraTransform',toolset=bridge.EDITOR);moved['location']['x']+=100;call('SetCameraTransform',{'transform':moved},bridge.EDITOR);r['camera_rejected']=wait(lambda v:v['state']=='compact-rejected');cleanup();r['moved_camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        verify(r);r['status']='pass';print(json.dumps({'status':'pass','compact':r['compact'],'resumed':r['resumed']['completed']}),flush=True)
    finally:dest.write_text(json.dumps(r,indent=2)+'\n');c.close()
if __name__=='__main__':main()
