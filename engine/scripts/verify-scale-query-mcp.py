#!/usr/bin/env python3
"""Exercise bounded publication-tagged surface queries on the native host."""
import argparse,hashlib,importlib.util,json,math,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def load(name,path):
 s=importlib.util.spec_from_file_location(name,ROOT/path);m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
bridge=load('bridge','scripts/verify-global-mcp.py');witness=load('witness','scripts/scale-transition-evidence.py')
def verify(r):
 assert r['state']=='completed' and 'error' not in r
 assert r['query_id'] and isinstance(r['stale'],bool)
 assert isinstance(r['hit'],bool)
 for k in ['publication','current_publication']:
  assert isinstance(r[k],(int,float)) and math.isfinite(r[k]) and int(r[k])==r[k]
 assert r['publication']>0 and r['current_publication']>=r['publication']
 assert r['stale']==(r['publication']!=r['current_publication'])
 assert math.isfinite(r['worker_ms']) and r['worker_ms']>=0
 origin=witness.vector(r['origin_m']);d=witness.vector(r['direction'])
 assert math.isclose(math.sqrt(witness.dot(origin,origin)),6371000+20000,abs_tol=1e-7)
 assert math.isclose(witness.dot(d,d),1,abs_tol=1e-12)
 tilt=r.get('tilt_degrees',0);assert math.isfinite(tilt) and abs(tilt)<=180
 assert math.isclose(witness.dot(d,origin)/(6371000+20000),-math.cos(math.radians(tilt)),abs_tol=1e-12)
 if r['hit']:
  t=r['distance_m'];assert math.isfinite(t) and 0<=t<=100000
  p=witness.vector(r['position_m'])
  assert all(math.isclose(x,a+t*v,abs_tol=1e-7) for x,a,v in zip(p,origin,d))
  assert math.isclose(math.sqrt(witness.dot(p,p))-6371000,r['height_above_reference_m'],abs_tol=1e-7)
  witness.witness(origin,d,t,r['triangle_m'])
 else:assert r['distance_m'] is None and 'position_m' not in r and 'triangle_m' not in r

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=ROOT/'evidence/phase-6/surface-query');args=parser.parse_args();out=args.output
 out.mkdir(parents=True,exist_ok=True)
 if (out/'native-query.json').exists():raise FileExistsError('Preserve earlier run; choose another output folder')
 c=bridge.module.UnrealMCP();report={'status':'fail','cases':[],'checks':[],'calls_ms':[]}
 def call(name,args=None):
  started=time.monotonic();r=bridge.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':'PlanetCompilerHost.PlanetScaleTools','tool_name':name,'arguments':args or {}}}));report['calls_ms'].append((time.monotonic()-started)*1000);return r
 def check(label,ok):
  report['checks'].append({'label':label,'passed':bool(ok)});assert ok,label
 def settle(after):
  deadline=time.monotonic()+30
  while time.monotonic()<deadline:
   r=call('GetScaleGlobeStatus')
   if r['publications']>after and not r['pending']:return r
   time.sleep(.1)
  raise TimeoutError('surface publication')
 def query(lat,lon):
  r=call('StartScaleSurfaceQuery',{'latitude':lat,'longitude':lon});assert 'error' not in r,r
  deadline=time.monotonic()+5
  while r['state']=='running':
   assert time.monotonic()<deadline,'surface query timeout';time.sleep(.02);r=call('GetScaleSurfaceQueryResult')
  verify(r);assert r['core_archive_sha256'].lower()==hashlib.sha256((ROOT/'build/core-release/libplanet_core.a').read_bytes()).hexdigest();return r
 try:
  c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'planet-surface-query','version':'1'}});c.request('notifications/initialized',notification=True)
  call('StopScaleGlobe');check('query without globe rejected','error' in call('StartScaleSurfaceQuery'))
  call('StartScaleGlobe');check('new lifecycle has no retained query',call('GetScaleSurfaceQueryResult')['state']=='absent');settle(0)
  for lat,lon in [(91,0),(0,181),(-91,0),(0,-181)]:check('invalid coordinates rejected','error' in call('StartScaleSurfaceQuery',{'latitude':lat,'longitude':lon}))
  for name,lat,lon in [('junction',0,0),('edge',0,45),('corner',35.264389682754654,45),('north',90,0),('south',-90,0),('opposite',-35,-135)]:
   before=call('GetScaleGlobeStatus')['publications'];call('TravelScaleGlobe',{'latitude':lat,'longitude':lon,'altitudeM':5000});status=settle(before)
   r=query(lat,lon);check(name+' current published near-surface hit',r['hit'] and not r['stale'] and r['publication']==status['publications']);report['cases'].append({'name':name,'result':r});print(name,r['height_above_reference_m'],flush=True)
  first=query(-35,-135);second=query(-35,-135)
  check('repeat new identity, same geometry',first['query_id']!=second['query_id'] and first['position_m']==second['position_m'] and first['triangle_m']==second['triangle_m'])
  before=call('GetScaleGlobeStatus')['publications'];call('TravelScaleGlobe',{'latitude':0,'longitude':45,'altitudeM':500})
  pending=call('GetScaleGlobeStatus');r=query(0,45);report['pending_query']={'before':pending,'result':r}
  check('query captures a committed publication',r['publication']>=before)
  # The retained result must become stale when a later mesh publishes.
  after=settle(before)
  if after['publications']==r['publication']:
   call('TravelScaleGlobe',{'latitude':35,'longitude':44,'altitudeM':500});after=settle(after['publications'])
  stale=call('GetScaleSurfaceQueryResult');verify(stale);report['stale_query']=stale
  check('old result explicitly stale',stale['query_id']==r['query_id'] and stale['stale'] and stale['current_publication']==after['publications'])
  started=call('StartScaleSurfaceQuery',{'latitude':35,'longitude':44});report['before_stop']=started
  call('StopScaleGlobe');check('stop releases query state','error' in call('GetScaleSurfaceQueryResult'))
  call('StartScaleGlobe');check('restart cannot expose previous result',call('GetScaleSurfaceQueryResult')['state']=='absent');settle(0)
  report['status']='pass'
 finally:
  (out/'native-query.json').write_text(json.dumps(report,indent=2)+'\n');c.close()
if __name__=='__main__':main()
