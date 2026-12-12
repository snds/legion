#!/usr/bin/env python3
"""Bounded automatic capacity recovery, request identity and no busy retry."""
import argparse,importlib.util,json,time,urllib.error
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('playback',ROOT/'scripts/verify-scale-morph-playback-mcp.py');playback=importlib.util.module_from_spec(s);s.loader.exec_module(playback);bridge=playback.bridge

def verify(r):
    for name,request in [('same_request',2),('newest_waiting',4)]:
        d=r[name];c=d['completed'];event=c['compact_publication'];source=d['before']['session_publication']
        assert c['automatic_capacity_recovery'] and c['recovery_attempts']==1 and c['recovery_source_version']==source and c['recovery_request_id']==2
        assert c['last_rejected_request_id']==2 and c['last_rejected_source_version']==source and 'region budget' in c['last_rejection_reason']
        assert event['kind']=='compact-endpoint' and event['source_version']==source and event['session_publication']==source+1 and event['request_id']==1 and event['checked_vertices']==56976
        assert c['request_id']==c['displayed_request_id']==request and c['request_attempt']==3 and c['source_request_id']==1
        assert c['source_version']==c['admitted_source_version']==source+1 and c['snapshot_vertices']==56976 and c['session_publication']==source+62
        assert c['pending_request_id']==c['active_request_id']==0 and not c['request_retry_required']
        assert [x['session_publication'] for x in d['samples']]==list(range(source+2,source+63)) and all(x['request_id']==request for x in d['samples'])
        assert 0<c['peak_resident_components']<=1536 and 0<c['candidate_regions']<=768
        assert c['prepared_target_camera_m']==c['admitted_camera_m']==d['destination']['pending_camera_m']
        playback.verify(d);playback.verify_render(d)
    d=r['newest_waiting'];assert d['middle']['pending_request_id']==3 and d['destination']['pending_request_id']==4 and d['staging']['recovery_attempts']==1
    d=r['failed_recovery'];v=d['rejected'];assert v['state']=='compact-rejected' and v['recovery_attempts']==1 and v['request_retry_required'] and v['pending_request_id']==2 and v['active_request_id']==0
    assert 'compact_publication' not in v and v['components']==573 and v['retained_vertices']==85109 and v['retained_world_witnesses']==4
    assert v['session_publication']==d['before']['session_publication'] and d['held']['session_publication']==v['session_publication'] and d['held']['recovery_attempts']==1 and d['held']['request_attempt']==2
    again=d['rejected_again'];assert again['state']=='interrupted-rejected' and again['recovery_attempts']==1 and again['request_attempt']==3 and again['pending_request_id']==3 and again['request_retry_required'] and again['session_publication']==v['session_publication']
    assert d['held_again']['recovery_attempts']==1 and d['held_again']['request_attempt']==3
    c=d['completed'];assert c['request_id']==4 and c['request_attempt']==4 and c['source_version']==v['session_publication'] and c['recovery_attempts']==1 and 'compact_publication' not in c
    playback.verify(d);playback.verify_render(d)
    d=r['cancelled'];v=d['after'];assert d['observed']['recovery_attempts']==1 and d['observed']['staged_components']>0
    assert v['state']=='cancelled' and v['worker_finished'] and v['components']==v['staged_components']==v['running_cooks']==v['ready_states']==v['active_request_id']==v['pending_request_id']==0
    assert v['session_publication']==d['cancel']['session_publication'] and d['camera_restored']

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'recovery.json';assert not dest.exists()
    client=bridge.module.UnrealMCP();r={'status':'fail','scope':'Opt-in automatic recovery for completed fixed-camera endpoints; not live camera scheduling, GPU FPS or smooth travel acceptance','calls':[]}
    def call(name,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        started=time.monotonic();v=bridge.unpack(client.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':name,'arguments':args or {}}}));r['calls'].append({'name':name,'wall_ms':(time.monotonic()-started)*1000});return v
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
    def queue(lat=48,lon=-23):return call('QueueScaleMorphDestination',{'latitude':lat,'longitude':lon,'aboveSurfaceM':500})
    def completed():return wait(lambda v:v['state']=='completed' and v['render_complete'] and v['pending_request_id']==0)
    def start(reject=False):
        assert call('StartScaleMorphPlayback',{'recoverCapacity':True,'rejectRecoveryCook':reject})['state']=='preparing'
        wait(lambda v:v['state']=='playing' and v['published_states']>=12);queue(89.75,40);return completed()
    def cleanup():
        v=call('CancelScaleMorphPlayback');wait(lambda x:x['worker_finished'] and x['components']==x['staged_components']==x['running_cooks']==x['active_request_id']==x['pending_request_id']==0);return v
    def collect(d):
        d['completed']=completed();d['samples']=[];d['render_frames']=[]
        for offset in range(0,61,16):d['samples']+=call('GetScaleMorphPlaybackPage',{'offset':offset,'limit':16})['samples']
        for offset in range(0,d['completed']['render_submissions'],64):d['render_frames']+=call('GetScaleMorphPlaybackRenderPage',{'offset':offset,'limit':64})['frames']
        d['render_summary']=playback.verify_render(d);d['cleanup']=cleanup();d['camera_preserved']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
    try:
        end=time.monotonic()+45
        while True:
            try:client.request('initialize',{'protocolVersion':client.version,'capabilities':{},'clientInfo':{'name':'planet-native-recovery','version':'1'}});break
            except urllib.error.URLError as error:
                if not isinstance(error.reason,ConnectionRefusedError) or time.monotonic()>end:raise
                time.sleep(1)
        client.request('notifications/initialized',notification=True)
        for name in ['StopScaleGlobe','CancelScaleMorphProbe','CancelScaleMorphCostProbe','CancelScaleMorphPlayback']:call(name)
        camera=call('GetCameraTransform',toolset=bridge.EDITOR)
        d=r['same_request']={};d['before']=start();d['destination']=queue();collect(d);print('same request recovered',flush=True)
        d=r['newest_waiting']={};d['before']=start();queue();d['staging']=wait(lambda v:v['recovery_attempts']==1 and v['state']=='replacement-staging' and v['staged_components']>0);d['middle']=queue(48,-24);d['destination']=queue(48,-25);collect(d);print('newest waiting recovered',flush=True)
        d=r['failed_recovery']={};d['before']=start(True);queue();d['rejected']=wait(lambda v:v['state']=='compact-rejected' and v['worker_finished'] and v['running_cooks']==0);time.sleep(.5);d['held']=state();queue();d['rejected_again']=wait(lambda v:v['state']=='interrupted-rejected' and v['request_attempt']==3 and v['active_request_id']==0);time.sleep(.5);d['held_again']=state();queue(89.7,60);collect(d);print('failed recovery held without retry loop',flush=True)
        d=r['cancelled']={};start();queue();d['observed']=wait(lambda v:v['recovery_attempts']==1 and v['state']=='replacement-staging' and v['staged_components']>0);queue(48,-24);d['cancel']=cleanup();d['after']=state();d['camera_restored']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        verify(r);r['status']='pass';print('automatic recovery checks passed',flush=True)
    finally:dest.write_text(json.dumps(r,indent=2)+'\n');client.close()
if __name__=='__main__':main()
