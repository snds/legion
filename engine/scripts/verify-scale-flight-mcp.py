#!/usr/bin/env python3
"""Measure native automatic routes without screenshot requests during flight."""
import importlib.util
import json
import math
import time
import hashlib
import argparse
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('bridge',ROOT/'scripts/verify-global-mcp.py')
b=importlib.util.module_from_spec(spec);spec.loader.exec_module(b)

def verify(r):
    assert r['state']=='completed',r['state']
    assert not r['truncated'] and r['width']>0 and r['height']>0
    t=r['render_times_s'];assert len(t)>5
    assert all(y>x for x,y in zip(t,t[1:])), 'nonmonotonic frame timestamps'
    assert len(set(r['frame_numbers']))==len(t),'duplicate rendered frame identity'
    span=t[-1]-t[0];assert span>=r['duration_requested_s']*.9,'short recording'
    fps=(len(t)-1)/span
    assert math.isclose(fps,r['average_fps'],rel_tol=1e-9)
    dt=sorted((y-x)*1000 for x,y in zip(t,t[1:]))
    for k,q in [('p95_frame_ms',.95),('p99_frame_ms',.99),('max_frame_ms',1)]:
        assert math.isclose(dt[math.ceil(len(dt)*q)-1],r[k],rel_tol=1e-8,abs_tol=1e-5)
    assert len(r['views'])>=r['duration_requested_s']*2,'missing submitted view samples'
    for v in r['views']:
        assert all(math.isfinite(x) for x in v['camera_m'])
        assert abs(math.sqrt(sum(x*x for x in v['camera_m']))-6371000-v['altitude_reference_m'])<1e-5
        a=v['camera_m'];c=v['committed_camera_m']
        assert math.isclose(math.dist(a,c),v['camera_distance_from_committed_m'],abs_tol=1e-4)
    views=r['views'];route=r['route']
    if route=='stationary':assert math.dist(views[0]['camera_m'],views[-1]['camera_m'])<.001
    if route=='descent':assert views[0]['altitude_reference_m']>19e6 and views[-1]['altitude_reference_m']<10000
    if route in ('edge','corner'):
        longitude=[math.degrees(math.atan2(v['camera_m'][1],v['camera_m'][0])) for v in views]
        assert min(longitude)<44.9 and max(longitude)>45.1,'did not cross face longitude'
    if route=='corner':
        latitude=[math.degrees(math.asin(v['camera_m'][2]/math.sqrt(sum(x*x for x in v['camera_m'])))) for v in views]
        assert min(latitude)<35.2 and max(latitude)>35.3,'did not cross corner latitude'
    if route=='pole':assert views[0]['camera_m'][0]>1000 and views[-1]['camera_m'][0]<-1000,'did not cross pole'
    return {'average_fps':fps,'p95_frame_ms':r['p95_frame_ms'],'p99_frame_ms':r['p99_frame_ms'],
            'max_frame_ms':r['max_frame_ms'],'frames':len(t),'width':r['width'],'height':r['height'],
            'publications_during_flight':r['views'][-1]['publication']-r['views'][0]['publication'],
            'max_camera_distance_from_committed_m':max(v['camera_distance_from_committed_m'] for v in r['views'])}

def verify_publications(r):
    prior=None
    for p in r['publications']:
        stamps=[p[k] for k in ['request_s','worker_start_s','worker_end_s','upload_start_s','published_s']]
        assert all(math.isfinite(t) for t in stamps) and stamps==sorted(stamps)
        for key in ['created','reused','retired','tiles']:
            assert isinstance(p[key],(float,int)) and int(p[key])==p[key] and 0<=p[key]<=384
        assert p['created']+p['reused']==p['tiles']
        for key,seconds in [('worker_ms',stamps[2]-stamps[1]),('upload_wall_ms',stamps[4]-stamps[3]),('request_to_publication_ms',stamps[4]-stamps[0])]:
            assert math.isclose(p[key],seconds*1000,abs_tol=.001)
        for key in ['upload_cpu_ms','publication_cpu_ms']:assert 0<=p[key]<=p['upload_wall_ms']+.001
        if prior:assert p['publication']==prior['publication']+1 and p['published_s']>prior['published_s']
        prior=p
    for v in r['views']:assert math.isfinite(v['committed_camera_age_ms']) and v['committed_camera_age_ms']>=0

spec_t=importlib.util.spec_from_file_location("transition",ROOT/"scripts/scale-transition-evidence.py")
transition=importlib.util.module_from_spec(spec_t);spec_t.loader.exec_module(transition)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=ROOT/'evidence/phase-6/flight');parser.add_argument('--routes',nargs='+',choices=['stationary','descent','edge','corner','pole'],default=['stationary','descent','edge','corner','pole']);parser.add_argument('--transitions',action='store_true');args=parser.parse_args()
    out=args.output;out.mkdir(parents=True,exist_ok=True)
    if (out/'summary.json').exists():raise FileExistsError('Preserve prior evidence; choose a fresh --output directory')
    c=b.module.UnrealMCP();report={'status':'fail','measurement':'Viewport render-thread callback cadence, not GPU presentation FPS','routes':{}}
    def call(n,a=None,toolset='PlanetCompilerHost.PlanetScaleTools'):
        return b.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':toolset,'tool_name':n,'arguments':a or {}}}))
    try:
        c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-flight-proof','version':'1'}})
        c.request('notifications/initialized',notification=True)
        report['initial_state']=call('GetScaleGlobeStatus')
        call('StopScaleGlobe') # Rebind a fresh owned viewport lifecycle after lock/resume.
        call('StartScaleGlobe')
        for route in args.routes:
            r=call('StartScaleFlight',{'route':route,'durationSeconds':20,'measureTransitions':args.transitions});assert 'error' not in r,r
            deadline=time.monotonic()+45
            while True:
                time.sleep(1)
                status=call('GetScaleGlobeStatus');state=status.get('flight_state','')
                if state not in ('running','warming') and not status.get('transition_probe_pending',False):break
                assert time.monotonic()<deadline,'flight deadline'
            r=call('GetScaleFlightResult');(out/(route+'.json')).write_text(json.dumps(r,indent=2)+'\n')
            assert r['core_archive_sha256'].lower()==hashlib.sha256((ROOT/'build/core-release/libplanet_core.a').read_bytes()).hexdigest()
            report['routes'][route]=verify(r)
            if args.transitions:report['routes'][route]['transitions']=transition.verify_transitions(r)
            if 'publications' in r:
                verify_publications(r)
                audit=call('AuditScaleGlobe');assert audit['matches'] and audit['registered_components']<=768,audit
                (out/(route+'-geometry.json')).write_text(json.dumps(audit,indent=2)+'\n')
                if 'shared_upload_positions_exact' in audit:assert audit['shared_upload_positions_exact'] and audit['maximum_shared_upload_gap_cm']==0 and audit['shared_vertex_comparisons']>0,audit
            print(route,json.dumps(report['routes'][route]),flush=True)
        report['status']='pass'
    finally:
        (out/'summary.json').write_text(json.dumps(report,indent=2)+'\n');c.close()
if __name__=='__main__':main()
