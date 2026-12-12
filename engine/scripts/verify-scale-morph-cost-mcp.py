#!/usr/bin/env python3
"""Measure batched native whole-globe refit costs; preserve failed runs."""
import argparse,importlib.util,json,math,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('bridge',ROOT/'scripts/verify-global-mcp.py');bridge=importlib.util.module_from_spec(s);s.loader.exec_module(bridge)
def verify(r,require_colors=False):
    assert r['state']=='completed' and r['cleanup_confirmed'] and 0<r['regions']<=768
    assert [s['alpha'] for s in r['samples']]==([0,.25,.5,.75,1,1] if r.get('retirement_requested') else [0,.25,.5,.75,1])
    if r.get('retirement_requested'):
        assert r['compact_endpoint_published'] and r['old_surface_queryable_during_staging'] and 0<r['compact_regions']<=384
        for key,limit in [('retirement_displacement_m',.15),('retirement_near_displacement_m',.005),('retirement_color_error',.5+1e-9)]:assert math.isfinite(r[key]) and 0<=r[key]<=limit
        assert all(math.isfinite(r[k]) and r[k]>=0 for k in ['retirement_publication_cpu_ms','retirement_cleanup_cpu_ms'])
        assert len(r['retained_surface_probes'])==4
        for probe in r['retained_surface_probes']:assert probe['world_owned'] and math.dist(probe['world_cm'],probe['expected_cm'])<=.1
    if require_colors:assert type(r['retarget_from_float_snapshot']) is bool
    for frame,sample in enumerate(r['samples']):
        if require_colors:
            assert type(sample['checked_color_vertices']) is int and (frame==5 or sample['checked_color_vertices']==r['samples'][0]['checked_color_vertices']) and 0<sample['checked_color_vertices']<=200000
            assert math.isfinite(sample['maximum_color_channel_error']) and 0<=sample['maximum_color_channel_error']<=.5+1e-9
        assert all(math.isfinite(sample[k]) and sample[k]>=0 for k in ['update_cpu_sum_ms','conversion_cpu_sum_ms'])
        assert [t['region'] for t in sample['traces']]==list(range(r['compact_regions'] if frame==5 else r['regions']))
        for t in sample['traces']:
            assert t['component_hit'] and t['world_hit'] and t['world_owned']
            tri=t['triangle_local_cm'];origin=t['origin_cm'];assert len(tri)==3 and all(len(v)==3 for v in tri)
            expected=[origin[i]+sum(v[i] for v in tri)/3 for i in range(3)]
            assert all(lo-1e-5<=x<=hi+1e-5 for lo,x,hi in zip(t['physics_bounds_min_cm'],expected,t['physics_bounds_max_cm']))
            for field in ['expected_cm','component_cm','world_cm']:
                assert len(t[field])==3 and all(math.isfinite(x) for x in t[field])
                assert math.dist(expected,t[field])<=.1
            midpoint=[(a+b)/2 for a,b in zip(t['start_cm'],t['end_cm'])]
            assert math.dist(midpoint,expected)<1e-5 and abs(math.dist(t['start_cm'],t['end_cm'])-200)<1e-4

def verify_preparation(r):
    """Check bounded compiled-plan accounting; timings are worker wall time, not FPS."""
    assert r['compiled_transition_plans'] is True
    for key,cap in [('upload_plan_logical_bytes',15218432),('color_plan_logical_bytes',18400000)]:
        assert type(r[key]) is int and 0<r[key]<=cap
    for key in ['plan_preparation_ms','physics_preparation_ms','preparation_ms']:
        assert math.isfinite(r[key]) and r[key]>=0
    rows=r['state_preparation'];assert len(rows)==len(r['samples'])
    for i,(row,sample) in enumerate(zip(rows,r['samples'])):
        assert row['state']==i and row['alpha']==sample['alpha'] and row['compact_endpoint']==(i==5)
        keys=['physics_ms']+(['geometry_ms','color_ms'] if i<5 else [])
        for key in keys:assert math.isfinite(row[key]) and row[key]>=0
        if i==5:assert 'geometry_ms' not in row and 'color_ms' not in row
    physics=sum(row['physics_ms'] for row in rows)
    assert physics<=r['physics_preparation_ms']+1e-6
    accounted=r['plan_preparation_ms']+r['physics_preparation_ms']+sum(row.get('geometry_ms',0)+row.get('color_ms',0) for row in rows)
    assert accounted<=r['preparation_ms']+1e-6

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--retarget',action='store_true');p.add_argument('--retire',action='store_true');p.add_argument('--fail-retirement',action='store_true');args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True);dest=args.output/'cost.json';assert not dest.exists()
    c=bridge.module.UnrealMCP();report={'status':'fail','calls':[]}
    def call(n,args=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        start=time.monotonic();r=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':n,'arguments':args or {}}}));report['calls'].append({'name':n,'wall_ms':(time.monotonic()-start)*1000,'state':r.get('state') if isinstance(r,dict) else None});return r
    try:
        c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-morph-cost','version':'1'}});c.request('notifications/initialized',notification=True)
        call('StopScaleGlobe');call('CancelScaleMorphProbe');call('CancelScaleMorphCostProbe')
        camera=call('GetCameraTransform',toolset=bridge.EDITOR)
        r=call('StartScaleMorphCostProbe',{'retarget':args.retarget,'retire':args.retire,'failRetirementCook':args.fail_retirement});assert r['state']=='preparing'
        assert 'error' in call('StartScaleMorphCostProbe') and 'error' in call('StartScaleGlobe') and 'error' in call('StartScaleMorphProbe')
        deadline=time.monotonic()+175;previous=''
        while r['state'] not in ['completed','failed','cancelled']:
            assert time.monotonic()<deadline;time.sleep(.01);r=call('GetScaleMorphCostProbeResult')
            assert 0<=r.get('running_cooks',0)<=4 and 0<=r.get('components',0)<=768 and 0<=r.get('retirement_pending_components',0)<=384 and 0<=r.get('owned_components',0)<=1152
            state=(r['state'],r.get('frame'))
            if state!=previous:print(state,flush=True);previous=state
        report['summary']=r
        assert call('GetScaleMorphCostProbeResult')==r
        result=json.loads(json.dumps(r))
        for frame,sample in enumerate(result['samples']):
            sample['traces']=[]
            for offset in range(0,sample['trace_count'],64):
                page=call('GetScaleMorphCostTracePage',{'frame':frame,'offset':offset,'limit':64})
                assert page['id']==r['id'] and page['frame']==frame and page['offset']==offset and page['total']==sample['trace_count']
                sample['traces'].extend(page['traces'])
        if r.get('failed_trace_count'):
            result['failed_frame_traces']=[]
            for offset in range(0,r['failed_trace_count'],64):
                page=call('GetScaleMorphCostTracePage',{'frame':len(r['samples']),'offset':offset,'limit':64});result['failed_frame_traces'].extend(page['traces'])
        report['result']=result
        if args.fail_retirement:
            assert result['state']=='failed' and result['old_surface_retained'] and not result.get('compact_endpoint_published',False)
            assert len(result['retained_surface_probes'])==4
            for probe in result['retained_surface_probes']:assert probe['world_owned'] and math.dist(probe['world_cm'],probe['expected_cm'])<=.1
            cleanup=call('CancelScaleMorphCostProbe');assert cleanup['cleanup_confirmed'];report['failure_cleanup']=cleanup
            deadline=time.monotonic()+10
            while call('GetScaleGlobeStatus')['collision_running_jobs']:
                assert time.monotonic()<deadline;time.sleep(.01)
            report['status']='pass';print('Failed compact cook preserved the complete old surface and cleaned up on cancel',flush=True);return
        verify(result,True)
        verify_preparation(result)
        assert result['retarget_from_float_snapshot']==args.retarget
        assert all(s['checked_color_vertices']>0 and 0<=s['maximum_color_channel_error']<=.5+1e-9 for s in result['samples'])
        assert 'error' in call('GetScaleMorphCostTracePage',{'frame':0,'offset':0,'limit':65})
        assert 'error' in call('GetScaleMorphCostTracePage',{'frame':0,'offset':-1,'limit':32})
        assert call('GetCameraTransform',toolset=bridge.EDITOR)==camera
        report['camera_preserved']=True
        # Cancel during worker preparation, then exercise component cleanup too.
        assert call('StartScaleMorphCostProbe')['state']=='preparing'
        cancelled=call('CancelScaleMorphCostProbe');assert cancelled['state']=='cancelled' and cancelled['cleanup_confirmed']
        report['worker_cancel']=cancelled
        deadline=time.monotonic()+10
        while True:
            restarted=call('StartScaleMorphCostProbe',{'retarget':args.retarget,'retire':args.retire,'cancelRetirementCook':args.retire})
            if 'error' not in restarted:break
            assert time.monotonic()<deadline;time.sleep(.01)
        assert restarted['state']=='preparing'
        deadline=time.monotonic()+(175 if args.retire else 10)
        while True:
            state=call('GetScaleMorphCostProbeResult')
            if args.retire and state['state']=='cancelled':
                assert state['jobs_after_retirement_cook_start']>0 and state['cleanup_confirmed'];cancelled=state;break
            assert state['state'] not in ['failed','completed','cancelled']
            if not args.retire and state['state']=='cooking' and state['components']>0:
                cancelled=call('CancelScaleMorphCostProbe');assert cancelled['state']=='cancelled' and cancelled['cleanup_confirmed'];break
            assert time.monotonic()<deadline;time.sleep(.01)
        report['before_component_cancel']=state
        while True:
            state=call('GetScaleGlobeStatus')
            if state['collision_running_jobs']==0:break
            assert time.monotonic()<deadline;time.sleep(.01)
        assert call('GetScaleMorphCostProbeResult')['state']=='cancelled'
        report['component_cancel']=cancelled;report['after_cancel']=state;report['status']='pass'
    finally:
        dest.write_text(json.dumps(report,indent=2)+'\n');c.close()
    print('All full-size native refit samples pass',flush=True)
if __name__=='__main__':main()
