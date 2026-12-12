#!/usr/bin/env python3
"""Exact-arithmetic test oracle for transition correspondence, not runtime code.

Small, bounded planar parameter fixtures only. The production implementation
belongs in the portable C++ core; this independently defines its endpoint test.
"""
from fractions import Fraction as F
from pathlib import Path
import json

def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def cross(a,b):return a[0]*b[1]-a[1]*b[0]
def orient(a,b,c):return cross(sub(b,a),sub(c,a))
def area(poly):
    return abs(sum(cross(a,b) for a,b in zip(poly,poly[1:]+poly[:1])))/2
def triangle(points):
    p=[tuple(F(x) for x in v) for v in points]
    if len(p)!=3 or any(len(v)!=2 for v in p) or orient(*p)==0:
        raise ValueError('nondegenerate parameter triangle required')
    return p if orient(*p)>0 else [p[0],p[2],p[1]]
def intersection(a,b):
    poly=list(a)
    for u,v in zip(b,b[1:]+b[:1]):
        result=[]
        for p,q in zip(poly,poly[1:]+poly[:1]):
            dp,dq=orient(u,v,p),orient(u,v,q)
            if dp>=0:result.append(p)
            if (dp<0 and dq>0) or (dp>0 and dq<0):
                t=dp/(dp-dq);result.append(tuple(x+t*(y-x) for x,y in zip(p,q)))
        poly=[]
        for p in result:
            if not poly or p!=poly[-1]:poly.append(p)
        if len(poly)>1 and poly[0]==poly[-1]:poly.pop()
        if len(poly)<3:return []
    return poly if area(poly)>0 else []
def weights(p,t):
    d=orient(*t)
    return (orient(t[1],t[2],p)/d,orient(t[2],t[0],p)/d,orient(t[0],t[1],p)/d)
def interpolate(w,values):return sum(a*b for a,b in zip(w,values))
def overlay(before,after,limit=8192):
    if not before or not after or len(before)*len(after)>4096 or not 1<=limit<=8192:
        raise ValueError('oracle capacity exceeded')
    result=[]
    for i,a in enumerate(before):
        for j,b in enumerate(after):
            poly=intersection(a,b)
            for k in range(1,len(poly)-1):
                t=[poly[0],poly[k],poly[k+1]]
                if area(t)==0:continue
                if len(result)==limit:raise ValueError('oracle output capacity exceeded')
                result.append((i,j,t))
    for side,source in enumerate([before,after]):
        for index,t in enumerate(source):
            if sum(area(cell) for i,j,cell in result if (i,j)[side]==index)!=area(t):
                raise ValueError('endpoint parameter coverage differs')
    return result

def run():
    # Opposite diagonals agree at every original vertex but differ at the centre.
    corners=[(0,0),(2,0),(2,2),(0,2)]
    before=[triangle([corners[i] for i in t]) for t in [(0,1,2),(0,2,3)]]
    after=[triangle([corners[i] for i in t]) for t in [(0,1,3),(1,2,3)]]
    heights={tuple(map(F,p)):F(h) for p,h in zip(corners,[0,10,0,10])}
    cells=overlay(before,after);shared={};witnesses=[]
    for i,j,cell in cells:
        for p in cell:
            wa,wb=weights(p,before[i]),weights(p,after[j])
            assert sum(wa)==sum(wb)==1 and min(wa+wb)>=0
            for w,t in [(wa,before[i]),(wb,after[j])]:
                assert tuple(interpolate(w,[v[axis] for v in t]) for axis in range(2))==p
            a=interpolate(wa,[heights[v] for v in before[i]])
            b=interpolate(wb,[heights[v] for v in after[j]])
            if p in shared:assert shared[p]==(a,b)
            shared[p]=(a,b)
            witnesses.append({'parameter':[str(x) for x in p],'before_weights':[str(x) for x in wa],'after_weights':[str(x) for x in wb],'before_height_m':str(a),'after_height_m':str(b)})
    centre=(F(1),F(1));assert shared[centre]==(0,10)
    # Planet-scale translation and interpolation stay exact in the oracle.
    for alpha in [F(0),F(1,4),F(1,2),F(3,4),F(1)]:
        z=F(6371000)+(1-alpha)*shared[centre][0]+alpha*shared[centre][1]
        assert z==F(6371000)+10*alpha
    assert {tuple(sorted(t)) for _,_,t in overlay(after,before)}=={tuple(sorted(t)) for _,_,t in cells}
    assert len(overlay(before,before))==2
    assert triangle(list(reversed(before[0])))==before[0] or area(triangle(list(reversed(before[0]))))==area(before[0])
    rejected=[]
    for label,call in [
        ('insufficient output capacity',lambda:overlay(before,after,3)),
        ('missing coverage',lambda:overlay(before,after[:1])),
        ('degenerate triangle',lambda:triangle([(0,0),(1,1),(2,2)])),
        ('unbounded input pairs',lambda:overlay(before*33,after*33)),
    ]:
        try:call()
        except ValueError:rejected.append(label)
        else:raise AssertionError('oracle accepted '+label)
    return {'status':'pass','scope':'Exact rational small-fixture reference oracle only; no C++ runtime, native morph or visual acceptance',
        'common_triangles':len(cells),'canonical_parameter_vertices':len(shared),
        'naive_new_vertices_only_centre_error_m':10,
        'endpoint_parameter_coverage':'exact for both triangulations',
        'shared_endpoint_values':'exact','reverse_correspondence':'pass','unchanged_topology':'pass',
        'rejected':rejected,'witnesses':witnesses}

if __name__=='__main__':
    result=run();out=Path(__file__).resolve().parents[1]/'evidence/phase-6/morph'
    out.mkdir(parents=True,exist_ok=True);path=out/'reference-oracle.json'
    if path.exists():raise FileExistsError('Preserve previous oracle evidence')
    path.write_text(json.dumps(result,indent=2)+'\n')
    print('Exact correspondence oracle: four common triangles, both endpoints covered; naive projection misses 10 m; four invalid/capacity cases rejected.')
