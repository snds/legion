#!/usr/bin/env python3
"""Reject missing or contradicted native seam evidence; reuse ray verifier tests."""
import copy, importlib.util, json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('seams',root/'scripts/build-scale-seam-report.py')
v=importlib.util.module_from_spec(s);s.loader.exec_module(v)
a=json.loads((root/'evidence/phase-6/seams/flight/descent-geometry.json').read_text());v.audit(a)
mutations=[('matches',False),('shared_upload_positions_exact',False),('maximum_shared_upload_gap_cm',.000001),('maximum_shared_upload_gap_cm',float('nan')),('shared_vertex_comparisons',0),('shared_vertex_comparisons',1.5),('shared_vertex_comparisons',float('inf')),('registered_components',769)]
for key,value in mutations:
    bad=copy.deepcopy(a);bad[key]=value
    try:v.audit(bad)
    except (AssertionError,ValueError,OverflowError):pass
    else:raise AssertionError(f'Accepted corrupted {key}')
for key in ['shared_upload_positions_exact','maximum_shared_upload_gap_cm','shared_vertex_comparisons']:
    bad=copy.deepcopy(a);del bad[key]
    try:v.audit(bad)
    except KeyError:pass
    else:raise AssertionError(f'Accepted missing {key}')
print('Native seam audit accepts valid evidence and rejects 11 corruptions/omissions.')
