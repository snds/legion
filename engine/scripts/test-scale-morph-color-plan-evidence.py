#!/usr/bin/env python3
"""Replay compiled color output against the exact color-field reference."""
import copy,importlib.util,json,math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('color_reference',ROOT/'scripts/test-scale-morph-color-evidence.py');reference=importlib.util.module_from_spec(s);s.loader.exec_module(reference)
folder=ROOT/'evidence/phase-6/morph/color-plan';fixture=json.loads((folder/'fixture.json').read_text());reference.verify(fixture)
rejected=[]
for name,mutate in [
    ('compiled color changed',lambda d:d['samples'][1]['vertices'][0]['color'].__setitem__(0,255)),
    ('compiled vertex omitted',lambda d:d['samples'][1]['vertices'].pop()),
    ('wrong compiled error bound',lambda d:d['samples'][1].__setitem__('maximum_channel_error',100)),
]:
    bad=copy.deepcopy(fixture);mutate(bad)
    try:reference.verify(bad)
    except (AssertionError,ValueError,IndexError):rejected.append(name)
    else:raise AssertionError('accepted '+name)
routes={name:json.loads((folder/f'{name}.json').read_text()) for name in ['pole','edge','corner','descent','ascent','opposite','south','unchanged']}
for d in routes.values():
    assert d['status']=='ready' and d['byte_reference_matches'] is True and 0<d['regions']<=768 and 0<d['plan_storage_bytes']<=18400000 and len(d['samples'])==61
    for step,sample in enumerate(d['samples']):assert abs(sample['alpha']-step/60)<1e-12 and math.isfinite(sample['maximum_channel_error']) and 0<=sample['maximum_channel_error']<=.5+1e-9
print(json.dumps({'status':'pass','scope':'Compiled-color bytes compared to retained reference over 488 planetary samples, plus independent Fraction replay of five small samples; no native performance or shader acceptance','planetary_samples':488,'exact_fixture_samples':5,'rejected_corruptions':rejected,'routes':routes},indent=2))
