#!/usr/bin/env python3
"""Exact retarget oracle starting from a saved actual intermediate float upload."""
from fractions import Fraction as F
from pathlib import Path
import importlib.util,json
ROOT=Path(__file__).resolve().parents[1]
s=importlib.util.spec_from_file_location('overlay',ROOT/'scripts/reference-scale-morph.py');o=importlib.util.module_from_spec(s);s.loader.exec_module(o)
def value(point,triangles,positions):
    values=[]
    for tri in triangles:
        w=o.weights(point,tri)
        if min(w)>=0:values.append(tuple(o.interpolate(w,[positions[p][c] for p in tri]) for c in range(3)))
    assert values and len(set(values))==1
    return values[0]
def run():
    record=json.loads((ROOT/'evidence/phase-6/morph/upload-near/fixture.json').read_text())
    shared=record['correspondence'];points=[tuple(F(x) for x in v['cube'][:2]) for v in shared['vertices']]
    source=[o.triangle([points[i] for i in t]) for t in shared['triangles']]
    snapshot=next(s for s in record['samples'] if s['alpha']==.5);current={}
    for patch in snapshot['patches']:
        origin=[F(x) for x in patch['origin_m']]
        for index,*local in patch['vertices']:
            position=tuple(origin[c]+F(local[c])/100 for c in range(3))
            if points[index] in current:assert current[points[index]]==position
            current[points[index]]=position
    corners=[(F(0),F(0)),(F(4),F(0)),(F(4),F(4)),(F(0),F(4))]
    results={};maximum_obsolete_jump=F(0)
    for name,centre,height in [('reverse',(F(2),F(2)),F(5)),('third_target',(F(3),F(1)),F(8))]:
        target=[o.triangle([corners[i],corners[(i+1)%4],centre]) for i in range(4)]
        target_positions={p:(p[0],p[1],F(6371000)) for p in corners};target_positions[centre]=(centre[0],centre[1],F(6371000)+height)
        cells=o.overlay(source,target);vertices={}
        for old,new,tri in cells:
            for p in tri:
                start=value(p,source,current);finish=value(p,target,target_positions)
                if p in vertices:assert vertices[p]==(start,finish)
                vertices[p]=(start,finish)
            # A subdivision must preserve the complete affine field, including
            # interiors, not merely match its newly introduced vertices.
            probes=tri+[tuple(sum(p[d] for p in tri)/3 for d in range(2))]
            for p in probes:
                w=o.weights(p,tri)
                for endpoint,tris,positions in [(0,source,current),(1,target,target_positions)]:
                    interpolated=tuple(o.interpolate(w,[vertices[v][endpoint][c] for v in tri]) for c in range(3))
                    assert interpolated==value(p,tris,positions)
        results[name]={'triangles':len(cells),'vertices':len(vertices),'initial_endpoint':'exact saved float surface','target_endpoint':'exact target triangle field'}
    old_triangles=[o.triangle([corners[i],corners[(i+1)%4],(F(2),F(2))]) for i in range(4)]
    old_positions={p:(p[0],p[1],F(6371000)) for p in corners};old_positions[(F(2),F(2))]=(F(2),F(2),F(6371005))
    for p in current:maximum_obsolete_jump=max(maximum_obsolete_jump,abs(value(p,old_triangles,old_positions)[2]-current[p][2]))
    assert maximum_obsolete_jump>0
    rejected=[]
    try:o.overlay(source,target,1)
    except ValueError:rejected.append('retarget output capacity')
    else:raise AssertionError('retarget capacity ignored')
    # Rounding fractional identities would alter the parameter field.
    assert any(any(x.denominator!=1 for x in p) for p in current)
    return {'status':'pass','scope':'Exact rational small-fixture retarget oracle; not C++ retargeting or native publication','source_alpha':.5,'source':'upload-near/fixture.json actual float centimetres','cases':results,'obsolete_endpoint_maximum_height_jump_m':float(maximum_obsolete_jump),'fractional_parameter_identity_required':True,'rejected':rejected}
if __name__=='__main__':
    out=ROOT/'evidence/phase-6/morph/retarget-reference.json'
    if out.exists():raise FileExistsError('Preserve prior retarget reference')
    result=run();out.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
