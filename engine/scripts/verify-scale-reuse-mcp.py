#!/usr/bin/env python3
"""Verify real component retention for unchanged geometry, separately from timing."""
import argparse,importlib.util,json,time
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('b',root/'scripts/verify-global-mcp.py');b=importlib.util.module_from_spec(s);s.loader.exec_module(b)
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path,default=root/'evidence/phase-6/reuse');args=parser.parse_args()
out=args.output;out.mkdir(parents=True,exist_ok=True)
if (out/'identity.json').exists():raise FileExistsError('Preserve the existing identity run')
c=b.module.UnrealMCP();report={'status':'fail'}
def call(name,args=None):return b.unpack(c.request('tools/call',{'name':'call_tool','arguments':{'toolset_name':'PlanetCompilerHost.PlanetScaleTools','tool_name':name,'arguments':args or {}}}))
def settle(after):
 end=time.monotonic()+20
 while time.monotonic()<end:
  r=call('GetScaleGlobeStatus')
  if r['publications']>after and not r['pending']:return r
  time.sleep(.1)
 raise RuntimeError('settle deadline')
try:
 c.request('initialize',{'protocolVersion':c.version,'capabilities':{},'clientInfo':{'name':'scale-reuse-identity','version':'1'}});c.request('notifications/initialized',notification=True)
 call('StopScaleGlobe');call('StartScaleGlobe');call('TravelScaleGlobe',{'latitude':89.85,'longitude':0,'altitudeM':500})
 first=settle(0);a=call('AuditScaleGlobe');assert a['matches']
 call('TravelScaleGlobe',{'latitude':89.85,'longitude':0,'altitudeM':500})
 second=settle(first['publications']);b_audit=call('AuditScaleGlobe');assert b_audit['matches']
 assert a['patches']==b_audit['patches'],'unchanged geometry replaced real components'
 p=second['last_publication'];assert p['created']==0 and p['reused']==second['tiles'] and p['retired']==0
 assert b_audit['registered_components']==second['tiles'],'unexpected resident component count'
 report.update(status='pass',first=first,second=second,before=a,after=b_audit)
 print('Native identity: all',p['reused'],'unchanged patches retain their actual components; zero uploads or retirements.')
finally:
 (out/'identity.json').write_text(json.dumps(report,indent=2)+'\n');c.close()
