#!/usr/bin/env python3
"""Replay compiled upload floats and validate full-route reference comparisons."""
import copy,importlib.util,json,math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('upload_reference',ROOT/'scripts/test-scale-morph-upload-evidence.py');reference=importlib.util.module_from_spec(s);s.loader.exec_module(reference)
folder=ROOT/'evidence/phase-6/morph/upload-plan';fixture=json.loads((folder/'fixture.json').read_text());reference.verify_fixture(fixture);rejected=[]
for name,mutate in [
    ('compiled float changed',lambda d:d['samples'][1]['patches'][0]['vertices'][0].__setitem__(1,99999)),
    ('compiled topology changed',lambda d:d['samples'][1]['patches'][0]['indices'].__setitem__(0,99999)),
    ('compiled error report changed',lambda d:d['samples'][1].__setitem__('maximum_error_m',1)),
    ('compiled origin off lattice',lambda d:d['samples'][1]['patches'][0]['origin_m'].__setitem__(0,1)),
]:
    bad=copy.deepcopy(fixture);mutate(bad)
    try:reference.verify_fixture(bad)
    except (AssertionError,ValueError,IndexError):rejected.append(name)
    else:raise AssertionError('accepted '+name)
routes={name:json.loads((folder/f'{name}.json').read_text()) for name in reference.NAMES}
for name,d in routes.items():
    assert d['status']=='ready' and d['float_reference_matches'] is True and 0<d['regions']<=768 and 0<d['plan_storage_bytes']<=15218432 and len(d['samples'])==61
    for step,sample in enumerate(d['samples']):
        assert abs(sample['alpha']-step/60)<1e-12
        for key,limit in [('maximum_error_m',.15),('maximum_near_error_m',.005)]:assert math.isfinite(sample[key]) and 0<=sample[key]<=limit
        assert type(sample['near_vertices']) is int and 0<=sample['near_vertices']<=200000
        if not sample['near_vertices']:assert sample['maximum_near_error_m']==0
    if name!='ascent':assert d['samples'][-1]['near_vertices']>0
print(json.dumps({'status':'pass','scope':'Compiled actual floats/topology/precision reports agree with retained sampler over 488 planetary fractions; five small outputs replay independently; near error is over captured nearby vertex witnesses, not a terrain-approximation certificate','planetary_samples':488,'exact_fixture_samples':5,'rejected_corruptions':rejected,'routes':routes},indent=2))
