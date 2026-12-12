#!/usr/bin/env python3
"""Native-shape evidence replay and adversarial mutations; shares driver verifiers."""
import argparse,copy,importlib.util,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def module(name):
    s=importlib.util.spec_from_file_location(name,ROOT/f'scripts/verify-scale-morph-{name}-mcp.py');m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m

def main():
    p=argparse.ArgumentParser();p.add_argument('--small',type=Path,required=True);p.add_argument('--planet',type=Path,required=True);a=p.parse_args()
    small=module('refit');planet=module('cost');s=json.loads(a.small.read_text());r=json.loads(a.planet.read_text());assert s['status']==r['status']=='pass';small.verify(s['result']);planet.verify(r['result'],'retarget_from_float_snapshot' in r['result'])
    rejected=[]
    for name,mutate in [
        ('missing planetary region',lambda d:d['samples'][1]['traces'].pop()),
        ('wrong fraction',lambda d:d['samples'][2].__setitem__('alpha',.9)),
        ('world miss',lambda d:d['samples'][1]['traces'][0].__setitem__('world_hit',False)),
        ('foreign body',lambda d:d['samples'][1]['traces'][0].__setitem__('world_owned',False)),
        ('incorrect native triangle',lambda d:d['samples'][1]['traces'][0]['triangle_local_cm'][0].__setitem__(0,999999)),
        ('false hit position',lambda d:d['samples'][1]['traces'][0]['world_cm'].__setitem__(0,999999)),
        ('stale bounds',lambda d:d['samples'][1]['traces'][0].__setitem__('physics_bounds_max_cm',[-1e12]*3)),
        ('nonfinite timing',lambda d:d['samples'][0].__setitem__('update_cpu_sum_ms',float('nan'))),
        ('missing cleanup',lambda d:d.__setitem__('cleanup_confirmed',False)),
    ]:
        data=copy.deepcopy(r['result']);mutate(data)
        try:planet.verify(data)
        except (AssertionError,ValueError,IndexError):rejected.append(name)
        else:raise AssertionError('accepted '+name)
    if 'retarget_from_float_snapshot' in r['result']:
        for name,mutate in [
            ('missing color comparison',lambda d:d['samples'][0].pop('checked_color_vertices')),
            ('zero checked colors',lambda d:d['samples'][1].__setitem__('checked_color_vertices',0)),
            ('nonfinite color error',lambda d:d['samples'][1].__setitem__('maximum_color_channel_error',float('nan'))),
            ('excess color rounding',lambda d:d['samples'][1].__setitem__('maximum_color_channel_error',1)),
        ]:
            data=copy.deepcopy(r['result']);mutate(data)
            try:planet.verify(data,True)
            except (AssertionError,ValueError,IndexError,KeyError):rejected.append(name)
            else:raise AssertionError('accepted '+name)
    if r['result'].get('retirement_requested'):
        for name,mutate in [
            ('missing compact state',lambda d:d['samples'].pop()),
            ('false compact publication',lambda d:d.__setitem__('compact_endpoint_published',False)),
            ('staging intercepted old collision',lambda d:d['retained_surface_probes'][0].__setitem__('world_owned',False)),
            ('excess retirement displacement',lambda d:d.__setitem__('retirement_near_displacement_m',.01)),
        ]:
            data=copy.deepcopy(r['result']);mutate(data)
            try:planet.verify(data,True)
            except (AssertionError,ValueError,IndexError,KeyError):rejected.append(name)
            else:raise AssertionError('accepted '+name)
    if r['result'].get('compiled_transition_plans'):
        planet.verify_preparation(r['result'])
        for name,mutate in [
            ('nonfinite physics preparation',lambda d:d['state_preparation'][1].__setitem__('physics_ms',float('nan'))),
            ('missing preparation state',lambda d:d['state_preparation'].pop()),
            ('unbounded upload plan',lambda d:d.__setitem__('upload_plan_logical_bytes',20000000)),
            ('false compact sampler timing',lambda d:d['state_preparation'][-1].__setitem__('geometry_ms',0)),
            ('incorrect physics total',lambda d:d.__setitem__('physics_preparation_ms',0)),
        ]:
            data=copy.deepcopy(r['result']);mutate(data)
            try:planet.verify_preparation(data)
            except (AssertionError,ValueError,IndexError,KeyError):rejected.append(name)
            else:raise AssertionError('accepted '+name)
    print(json.dumps({'status':'pass'  ,'small_trace_pairs':25,'planetary_trace_pairs':sum(len(x['traces']) for x in r['result']['samples']),'rejected_corruptions':rejected,'scope':'Saved analytical and per-region native triangle witnesses; no continuous motion or global nearest-hit proof'},indent=2))
if __name__=='__main__':main()
