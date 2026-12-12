#!/usr/bin/env python3
"""Actual native physics versus portable committed-mesh queries, with failure retention."""
import argparse,importlib.util,json,math,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('queries',ROOT/'scripts/verify-scale-query-mcp.py');v=importlib.util.module_from_spec(s);s.loader.exec_module(v)

def verify_physics(q,tolerance=.02):
 v.verify(q);assert not q['stale'] and q['physics_hit']==q['hit']
 assert math.isfinite(q['physics_trace_ms']) and q['physics_trace_ms']>=0
 assert q['physics_world_hit']==q['hit']
 if q['hit']:
  assert q['physics_world_owned'] and math.dist(q['position_m'],q['physics_world_position_m'])<=tolerance
  assert math.dist(q['position_m'],q['physics_position_m'])<=tolerance
  assert abs(q['distance_m']-q['physics_distance_m'])<=tolerance
  n=q['physics_normal'];assert math.isclose(sum(x*x for x in n),1,abs_tol=1e-5)
  assert sum(x*y for x,y in zip(n,q['direction']))<0,'physics normal must oppose entering ray'
 else:assert 'physics_position_m' not in q and 'physics_distance_m' not in q

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=ROOT/'evidence/phase-6/collision/native');args=parser.parse_args();out=args.output
 out.mkdir(parents=True,exist_ok=True)
 if (out/'collision.json').exists():raise FileExistsError('Choose fresh evidence folder')
 c=v.bridge.module.UnrealMCP();r={'status':'fail','cases':[],'checks':[],'samples':[]}
 def call(n,a=None):return v.bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':'PlanetCompilerHost.PlanetScaleTools','tool_name':n,'arguments':a or {}}}))
 def check(label,ok):r['checks'].append({'label':label,'passed':bool(ok)});assert ok,label
 def status():
  q=call('GetScaleGlobeStatus');assert 0<=q['collision_running_jobs']<=4 and 0<=q['collision_peak_jobs']<=4
  r['samples'].append(q);return q
 def settle(after,failure=False):
  end=time.monotonic()+90
  while time.monotonic()<end:
   q=status()
   if q['state'].startswith('replacement failed:'):
    if failure:return q
    raise RuntimeError(q['state'])
   if not failure and q['publications']>after and not q['pending']:assert q['collision_available'];return q
   time.sleep(.05)
  raise TimeoutError(q)
 def query(lat,lon,tilt,tolerance=.02):
  q=call('StartScaleSurfaceQuery',{'latitude':lat,'longitude':lon,'tiltDegrees':tilt});end=time.monotonic()+5
  while q.get('state')=='running':
   assert time.monotonic()<end;time.sleep(.01);q=call('GetScaleSurfaceQueryResult')
  verify_physics(q,tolerance);return q
 def audit():
  a=call('AuditScaleGlobe');assert a['matches'] and a['shared_upload_positions_exact'] and a['collision_components_ready'] and a['pending_collision_disabled'] and a['collision_peak_jobs']<=4
  assert all(p['cooked_triangles']==p['render_triangles'] and p['physics_state_creations']>0 for p in a['patches'])
  return a
 try:
  c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-collision','version':'1'}});c.request('notifications/initialized',notification=True)
  call('StopScaleGlobe');call('StartScaleGlobe');settle(0)
  for tilt in [-181,181]:check('invalid tilt rejected','error' in call('StartScaleSurfaceQuery',{'latitude':0,'longitude':0,'tiltDegrees':tilt}))
  for name,lat,lon in [('junction',0,0),('edge',0,45),('corner',35.264389682754654,45),('north',90,0),('south',-90,0),('opposite',-35,-135)]:
   old=status()['publications'];call('TravelScaleGlobe',{'latitude':lat,'longitude':lon,'altitudeM':5000});settle(old)
   for tilt in [0,35,180]:
    q=query(lat,lon,tilt);check(f'{name} tilt {tilt}: expected hit or deliberate miss',q['hit']==(tilt!=180));r['cases'].append({'name':name,'tilt':tilt,'result':q})
   r.setdefault('audits',[]).append(audit());print(name,'radial, angled, outward miss and actual-body audit pass',flush=True)
  prior=audit();pub=status()['publications'];call('TravelScaleGlobe',{'latitude':-35,'longitude':-135,'altitudeM':5000});same=settle(pub)
  check('unchanged render/collision components retained',prior['patches']==audit()['patches'] and same['last_publication']['created']==0)
  before=status();old_audit=audit();check('failure injection armed','error' not in call('InjectScaleCollisionFailure'))
  call('TravelScaleGlobe',{'latitude':89.85,'longitude':0,'altitudeM':500});failed=settle(before['publications'],True)
  check('failed cook preserves previous matching publication',failed['publications']==before['publications'] and failed['collision_available'] and not failed['pending'] and not failed['following'])
  check('failure retains actual components',old_audit['patches']==audit()['patches']);r['injected_failure']=failed
  r['retained_query']=query(-35,-135,0)
  call('TravelScaleGlobe',{'latitude':89.85,'longitude':0,'altitudeM':500});settle(before['publications']);audit();check('travel recovers after failure',True)
  pub=status()['publications'];check('flight failure injection armed','error' not in call('InjectScaleCollisionFailure'))
  check('failure flight starts','error' not in call('StartScaleFlight',{'route':'edge','durationSeconds':5}))
  aborted=settle(pub,True);r['aborted_flight']=call('GetScaleFlightResult')
  check('failed collision aborts flight instead of retrying silently',aborted['flight_state'].startswith('aborted:') and not aborted['following'] and aborted['publications']==pub)
  call('TravelScaleGlobe',{'latitude':89.85,'longitude':0,'altitudeM':500});settle(pub)
  for i in range(3):
   call('TravelScaleGlobe',{'latitude':0,'longitude':45,'altitudeM':500});q=status();r.setdefault('before_stop',[]).append(q)
   call('StopScaleGlobe');check('stop removes owned globe',call('GetScaleGlobeStatus')['state']=='absent')
   call('StartScaleGlobe');settle(0);audit()
  check('queued replacement observed before stop',any(q['pending'] for q in r['before_stop']))
  stopped=call('StopScaleGlobeWithPendingCollisionCook');r['pending_cook_stop']=stopped
  check('real collision cook pending at stop',stopped['jobs_before_stop']>0 and stopped['jobs_after_stop']>0)
  end=time.monotonic()+10
  while True:
   absent=call('GetScaleGlobeStatus');assert absent['state']=='absent'
   if absent['collision_running_jobs']==0:break
   assert time.monotonic()<end;time.sleep(.02)
  r['cancelled_cleanup']=absent
  check('cancelled cook discarded and slot released',absent['collision_discarded_jobs']>stopped['discarded_before'])
  call('StartScaleGlobe');settle(0);audit()
  r['status']='pass'
 finally:(out/'collision.json').write_text(json.dumps(r,indent=2)+'\n');c.close()
if __name__=='__main__':main()
