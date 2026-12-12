#!/usr/bin/env python3
"""Exercise bounded native refits and independently replay analytical expectations."""
import argparse,importlib.util,json,math,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('bridge',ROOT/'scripts/verify-global-mcp.py');bridge=importlib.util.module_from_spec(s);s.loader.exec_module(bridge)
def verify(r):
    assert r['state']=='completed' and r['cooked_triangles']==4 and r['cleanup_confirmed']
    assert [s['alpha'] for s in r['samples']]==[0,.25,.5,.75,1]
    for sample in r['samples']:
        a=sample['alpha'];assert sample['passed'] and sample['physics_creations']==r['initial_physics_creations'] and r['initial_physics_creations']>0
        assert math.isfinite(sample['update_cpu_ms']) and sample['update_cpu_ms']>=0
        assert sample['origin_cm']==[0,0,637100000]
        assert sample['local_cm']==[[-1000,-1000,0],[1000,-1000,0],[1000,1000,0],[-1000,1000,0],[0,0,a*1000]]
        assert sample['indices']==[0,1,4,1,2,4,2,3,4,3,0,4]
        assert sample['physics_bounds_min_cm']==[-1000,-1000,637100000]
        assert sample['physics_bounds_max_cm']==[1000,1000,637100000+a*1000]
        assert len(sample['traces'])==5
        for i,t in enumerate(sample['traces']):
            x,y=[(250,250),(-250,250),(-250,-250),(250,-250),(1250,0)][i]
            height=a*1000*(1-max(abs(x),abs(y))/1000)
            assert t['start_cm']==[x,y,637100000+height+100] and t['end_cm']==[x,y,637100000+height-100]
            expected=i<4;assert t['expected_hit']==t['component_hit']==t['world_hit']==expected
            if expected:
                p=[x,y,637100000+a*750];assert t['expected_cm']==p and t['world_owned']
                for key in ['component_cm','world_cm']:assert len(t[key])==3 and all(math.isfinite(v) for v in t[key]) and math.dist(t[key],p)<=.1
            else:assert not t['world_owned'] and 'component_cm' not in t and 'world_cm' not in t

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True);dest=args.output/'refit.json';assert not dest.exists()
    c=bridge.module.UnrealMCP();report={'status':'fail','calls':[]}
    def call(name,args=None):
        start=time.monotonic();r=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':'PlanetCompilerHost.PlanetScaleTools','tool_name':name,'arguments':args or {}}}));report['calls'].append({'name':name,'wall_ms':(time.monotonic()-start)*1000,'result':r});return r
    try:
        c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-refit','version':'1'}});c.request('notifications/initialized',notification=True)
        call('StopScaleGlobe');call('CancelScaleMorphProbe');r=call('StartScaleMorphProbe');assert r['state']=='cooking' and r['jobs_after_start']>0
        assert 'error' in call('StartScaleMorphProbe')
        end=time.monotonic()+60
        while r['state'] in ['cooking','sampling']:
            assert time.monotonic()<end;time.sleep(.02);r=call('GetScaleMorphProbeResult')
        report['result']=r;verify(r)
        assert call('GetScaleMorphProbeResult')==r,'completed result must stay stable'
        before=call('GetScaleGlobeStatus')['collision_discarded_jobs']
        cancelled=call('StartScaleMorphProbe',{'cancelImmediately':True});assert cancelled['state']=='cancelled' and cancelled['jobs_after_start']>0 and cancelled['cleanup_confirmed']
        deadline=time.monotonic()+10
        while True:
            state=call('GetScaleGlobeStatus')
            if state['collision_running_jobs']==0:break
            assert time.monotonic()<deadline;time.sleep(.02)
        assert state['collision_discarded_jobs']>before
        assert call('GetScaleMorphProbeResult')['state']=='cancelled'
        report['cancelled']=cancelled;report['cleanup']=state
        report['status']='pass'
    finally:
        dest.write_text(json.dumps(report,indent=2)+'\n');c.close()
    print('Five native refit states and 25 component/world trace pairs pass')
if __name__=='__main__':main()
