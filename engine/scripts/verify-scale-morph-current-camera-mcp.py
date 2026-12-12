#!/usr/bin/env python3
"""Native current-camera step bounds versus full portable triangle replay."""
import argparse,importlib.util,json,math,subprocess,time,urllib.error
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('playback',ROOT/'scripts/verify-scale-morph-playback-mcp.py');playback=importlib.util.module_from_spec(s);s.loader.exec_module(playback);bridge=playback.bridge

def core_camera(transform):
    p=transform['location'];return [p['x']*.01,p['y']*.01,(p['z']+637100000)*.01]
def verify(r):
    for name in ['fixed','moved']:
        d=r[name];playback.verify(d);playback.verify_render(d);expected=d['reference'];assert expected['status']=='pass' and len(expected['samples'])==61
        initial=core_camera(d['initial_camera']);seen_initial=seen_moved=False
        for row,reference in zip(d['samples'],expected['samples']):
            assert row['index']==reference['index'] and len(row['current_camera_m'])==3 and all(math.isfinite(x) for x in row['current_camera_m'])
            assert abs(row['current_global_step_m']-reference['global_m'])<1e-12 and abs(row['current_near_step_m']-reference['near_m'])<1e-12
            assert row['current_step_triangles']==reference['triangles'] and row['current_near_triangles']==reference['near_triangles']
            assert 0<row['current_query_nodes']<=26535 and 0<=row['current_query_triangles']<=400000 and row['current_near_triangles']<=row['current_query_triangles']
            assert 0<row['step_field_storage_bytes']<25000000 and math.isfinite(row['current_query_ms']) and row['current_query_ms']>=0
            assert abs(row['current_global_step_m']-row['maximum_step_m'])<1e-12
            if math.dist(row['current_camera_m'],initial)<1e-7:seen_initial=True
            else:
                assert name=='moved' and math.dist(row['current_camera_m'],core_camera(d['moved_camera']))<1e-7
                seen_moved=True
        assert seen_initial and seen_moved==(name=='moved')
    d=r['moved'];assert math.dist(core_camera(d['moved_camera']),core_camera(d['initial_camera']))>1499
    assert any(x['current_near_triangles']!=x['near_step_triangles'] for x in d['samples']), 'move did not exercise a different near set'

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'current-camera.json';assert not dest.exists()
    client=bridge.module.UnrealMCP();r={'status':'fail','scope':'Fixed destination with controlled camera movement and full portable replay; no live LOD following or visual acceptance','calls':[]}
    def call(name,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        start=time.monotonic();v=bridge.unpack(client.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':name,'arguments':args or {}}}));r['calls'].append({'name':name,'wall_ms':(time.monotonic()-start)*1000});return v
    def state():
        v=call('GetScaleMorphPlaybackResult');assert 0<=v['ready_states']<=2 and 0<=v['components']<=768 and v['running_cooks']<=4;return v
    def wait(predicate):
        end=time.monotonic()+110
        while True:
            v=state()
            if predicate(v):return v
            assert v['state'] not in ['failed','cancelled'],v
            assert time.monotonic()<end,v
            time.sleep(.004)
    def cleanup():
        v=call('CancelScaleMorphPlayback');end=time.monotonic()+15
        while True:
            after=state()
            if after['worker_finished'] and after['components']==after['staged_components']==after['running_cooks']==0:return v
            assert time.monotonic()<end;time.sleep(.02)
    try:
        end=time.monotonic()+45
        while True:
            try:client.request('initialize',{'protocolVersion':client.version,'capabilities':{},'clientInfo':{'name':'planet-current-camera','version':'1'}});break
            except urllib.error.URLError as error:
                if not isinstance(error.reason,ConnectionRefusedError) or time.monotonic()>end:raise
                time.sleep(1)
        client.request('notifications/initialized',notification=True)
        for name in ['StopScaleGlobe','CancelScaleMorphProbe','CancelScaleMorphCostProbe','CancelScaleMorphPlayback']:call(name)
        original=call('GetCameraTransform',toolset=bridge.EDITOR)
        for name in ['fixed','moved']:
            d=r[name]={};assert call('StartScaleMorphPlayback')['state']=='preparing';wait(lambda v:v['state']=='playing' and v['published_states']>=12);d['initial_camera']=call('GetCameraTransform',toolset=bridge.EDITOR)
            if name=='moved':
                moved=json.loads(json.dumps(d['initial_camera']));moved['location']['x']+=150000;call('SetCameraTransform',{'transform':moved},bridge.EDITOR);d['moved_camera']=call('GetCameraTransform',toolset=bridge.EDITOR)
            d['completed']=wait(lambda v:v['state']=='completed' and v['render_complete']);d['samples']=[];d['render_frames']=[]
            for offset in range(0,61,16):d['samples']+=call('GetScaleMorphPlaybackPage',{'offset':offset,'limit':16})['samples']
            for offset in range(0,d['completed']['render_submissions'],64):d['render_frames']+=call('GetScaleMorphPlaybackRenderPage',{'offset':offset,'limit':64})['frames']
            d['render_summary']=playback.verify_render(d);d['cleanup']=cleanup();d['camera_preserved']=call('GetCameraTransform',toolset=bridge.EDITOR)==original
            cameras=a.output/(name+'-cameras.txt');cameras.write_text(''.join(str(row['index'])+' '+' '.join(format(v,'.17g') for v in row['current_camera_m'])+'\n' for row in d['samples']))
            result=subprocess.run([str(ROOT/'build/core-release/planet-morph-step-reference'),str(cameras)],check=True,capture_output=True,text=True,timeout=60);d['reference']=json.loads(result.stdout);(a.output/(name+'-reference.json')).write_text(result.stdout)
            print(name,'native frames replayed',flush=True)
        verify(r);r['status']='pass';print('current-camera query and pose checks passed',flush=True)
    finally:dest.write_text(json.dumps(r,indent=2)+'\n');client.close()
if __name__=='__main__':main()
