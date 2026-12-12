#!/usr/bin/env python3
"""Exercise bounded visible playback; editor publications are not GPU FPS."""
import argparse,base64,importlib.util,json,math,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('bridge',ROOT/'scripts/verify-global-mcp.py');bridge=importlib.util.module_from_spec(s);s.loader.exec_module(bridge)
def verify(r):
    summary=r['completed'];rows=r['samples']
    assert summary['state']=='completed' and summary['published_states']==61 and len(rows)==61
    assert 0<summary['components']<=768 and 0<summary['maximum_ready_states']<=2
    assert rows[0]['elapsed_ms']==rows[0]['interval_ms']==0
    for i,row in enumerate(rows):
        assert row['index']==i and abs(row['alpha']-i/60)<1e-12 and row['transition']==summary['id']
        assert type(row['checked_vertices']) is int and 0<row['checked_vertices']<=200000
        for k in ['elapsed_ms','interval_ms','publication_cpu_ms','verification_cpu_ms','geometry_ms','color_ms','physics_ms']:
            assert math.isfinite(row[k]) and row[k]>=0
        if i:assert row['elapsed_ms']>rows[i-1]['elapsed_ms'] and abs(row['elapsed_ms']-rows[i-1]['elapsed_ms']-row['interval_ms'])<1e-5
        assert len(row['traces'])==4 and len({t['region'] for t in row['traces']})==4
        for t in row['traces']:
            assert t['world_owned'] and 0<=t['region']<summary['components']
            assert all(math.isfinite(x) for x in t['expected_cm']+t['world_cm']) and math.dist(t['expected_cm'],t['world_cm'])<=.1
    assert r['cleanup']['cleanup_confirmed'] and r['cleanup']['camera_restored'] and r['camera_preserved']

def verify_steps(r):
    expected=json.loads((ROOT/'evidence/phase-6/morph/step/pole.json').read_text())['steps']
    location=r['playback_camera']['location'];camera=[location['x']/100,location['y']/100,location['z']/100+6371000]
    for i,row in enumerate(r['samples']):
        for key in ['maximum_step_m','maximum_near_triangle_step_m','step_measurement_ms']:assert math.isfinite(row[key]) and row[key]>=0
        assert 0<=row['near_step_triangles']<=row['step_triangles']<=400000 and row['step_triangles']>0
        assert len(row['step_camera_m'])==3 and all(math.isfinite(v) for v in row['step_camera_m'])
        assert row['step_camera_m']==r['samples'][0]['step_camera_m'] and math.dist(row['step_camera_m'],camera)<1e-7
        if i==0:assert row['maximum_step_m']==row['maximum_near_triangle_step_m']==0
        else:
            e=expected[i-1]['source_camera']
            assert abs(row['maximum_step_m']-e['maximum_displacement_m'])<1e-12
            assert abs(row['maximum_near_triangle_step_m']-e['maximum_near_displacement_m'])<1e-12
            assert row['step_triangles']==e['checked_triangles'] and row['near_step_triangles']==e['near_triangles']

def verify_render(r):
    summary=r['completed'];frames=r['render_frames'];samples=r['samples']
    assert summary['render_complete'] and not summary['render_truncated']
    assert 0<len(frames)<=2048 and len(frames)==summary['render_submissions']
    assert len({f['frame'] for f in frames})==len(frames)
    completed=[f for f in frames if f['render_callback_s']>0]
    assert len(completed)==summary['render_callbacks'] and len(completed)>1
    assert completed[-1]['publication_index']==60
    last_index=-1;last_submission=0;last_callback=0
    for f in frames:
        index=f['publication_index'];assert type(index) is int and last_index<=index<=60
        assert f['width']>0 and f['height']>0
        start=f['submitted_s'];end=f['render_callback_s'];assert math.isfinite(start) and math.isfinite(end) and start>=last_submission
        assert start>=samples[index]['published_s']
        if index<60:assert start<samples[index+1]['published_s']
        if end:assert end>=start and end>=last_callback;last_callback=end
        last_index=index;last_submission=start
    return {'completed_callbacks':len(completed),'represented_publications':len({f['publication_index'] for f in completed}),
            'mean_callback_rate_hz':(len(completed)-1)/(completed[-1]['render_callback_s']-completed[0]['render_callback_s']),
            'largest_callback_interval_ms':max((b['render_callback_s']-a['render_callback_s'])*1000 for a,b in zip(completed,completed[1:])),
            'scope':'Render-thread viewport callbacks associated at submission; not GPU completion/display FPS'}

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--lifecycle',action='store_true');p.add_argument('--capture-motion',action='store_true');p.add_argument('--delay-midpoint',action='store_true');a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True);dest=a.output/'playback.json';assert not dest.exists()
    c=bridge.module.UnrealMCP();report={'status':'fail','calls':[]}
    def call(n,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        start=time.monotonic();r=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':n,'arguments':args or {}}}));report['calls'].append({'name':n,'wall_ms':(time.monotonic()-start)*1000,'state':r.get('state') if isinstance(r,dict) else None});return r
    def state():
        r=call('GetScaleMorphPlaybackResult');assert 0<=r['ready_states']<=2 and 0<=r['maximum_ready_states']<=2 and 0<=r['components']<=768 and 0<=r['running_cooks']<=4;return r
    def drain():
        deadline=time.monotonic()+15
        while not state()['worker_finished'] or call('GetScaleGlobeStatus')['collision_running_jobs']:
            assert time.monotonic()<deadline;time.sleep(.02)
    try:
        c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-morph-playback','version':'1'}});c.request('notifications/initialized',notification=True)
        call('StopScaleGlobe');call('CancelScaleMorphProbe');call('CancelScaleMorphCostProbe');call('CancelScaleMorphPlayback')
        camera=call('GetCameraTransform',toolset=bridge.EDITOR)
        r=call('StartScaleMorphPlayback',{'delayMidpoint':a.delay_midpoint});assert r['state']=='preparing'
        for name in ['StartScaleMorphPlayback','StartScaleGlobe','StartScaleMorphProbe','StartScaleMorphCostProbe']:assert 'error' in call(name)
        deadline=time.monotonic()+115;previous=None;report['captures']=[];capture_camera=None
        while r['state'] not in ['completed','failed','cancelled']:
            assert time.monotonic()<deadline;time.sleep(.01);r=state()
            if r['state']!=previous:print(r,flush=True);previous=r['state']
            if a.capture_motion and r['state']=='playing':
                if capture_camera is None:capture_camera=call('GetCameraTransform',toolset=bridge.EDITOR)
                before=r['published_states'];capture=call('CaptureViewport',{'captureTransform':capture_camera,'annotations':None,'bShowUI':False},bridge.EDITOR);after=state()
                image=base64.b64decode(capture['image']['data'],validate=True);assert image.startswith(b'\x89PNG')
                filename=f"motion-{len(report['captures']):03}.png";(a.output/filename).write_bytes(image)
                report['captures'].append({'file':filename,'transition':r['id'],'published_before':before,'published_after':after['published_states']})
                r=after
        if r['state']=='completed':
            render_deadline=time.monotonic()+10
            while not r['render_complete']:
                assert time.monotonic()<render_deadline,'no terminal renderer callback';time.sleep(.01);r=state()
        report['completed']=r
        assert r['injected_midpoint_delay']==a.delay_midpoint
        if a.delay_midpoint:assert r['waiting_ticks']>0
        assert r['state']=='completed',r
        report['samples']=[]
        for offset in range(0,61,16):
            page=call('GetScaleMorphPlaybackPage',{'offset':offset,'limit':16});assert page['id']==r['id'] and page['offset']==offset and page['total']==61;report['samples']+=page['samples']
        report['render_frames']=[]
        for offset in range(0,r['render_submissions'],64):
            page=call('GetScaleMorphPlaybackRenderPage',{'offset':offset,'limit':64});assert page['id']==r['id'] and page['offset']==offset and page['total']==r['render_submissions'];report['render_frames']+=page['frames']
        report['render_summary']=verify_render(report)
        report['playback_camera']=call('GetCameraTransform',toolset=bridge.EDITOR)
        verify_steps(report)
        if not a.capture_motion:assert report['render_summary']['represented_publications']==61
        assert 'error' in call('GetScaleMorphPlaybackRenderPage',{'limit':65})
        for args in [{'offset':-1},{'limit':17},{'offset':62}]:assert 'error' in call('GetScaleMorphPlaybackPage',args)
        final_camera=call('GetCameraTransform',toolset=bridge.EDITOR)
        capture=call('CaptureViewport',{'captureTransform':final_camera,'annotations':None,'bShowUI':False},bridge.EDITOR)
        image=base64.b64decode(capture['image']['data'],validate=True);assert image.startswith(b'\x89PNG');(a.output/'endpoint.png').write_bytes(image)
        report['cleanup']=call('CancelScaleMorphPlayback');drain();report['camera_preserved']=call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        verify(report)
        if a.lifecycle:
            report['cancellations']=[]
            for phase in ['preparing','cooking','playing']:
                r=call('StartScaleMorphPlayback');assert r['state']=='preparing';deadline=time.monotonic()+115
                while phase!='preparing' and not (r['state']==phase and (phase!='cooking' or r['components']>0)):
                    assert r['state'] not in ['completed','failed','cancelled'] and time.monotonic()<deadline;time.sleep(.005);r=state()
                before=r;cancel=call('CancelScaleMorphPlayback');assert cancel['state']=='cancelled' and cancel['cleanup_confirmed'] and cancel['camera_restored'];drain();after=state();assert after['published_states']==cancel['published_states'] and after['components']==0 and after['ready_states']==0
                assert call('GetCameraTransform',toolset=bridge.EDITOR)==camera
                report['cancellations'].append({'phase':phase,'before':before,'cancel':cancel,'after':after})
        report['status']='pass';print('61 bounded whole-globe publications, 244 owned world-query witnesses and camera restoration pass',flush=True)
    finally:
        dest.write_text(json.dumps(report,indent=2)+'\n');c.close()
if __name__=='__main__':main()
