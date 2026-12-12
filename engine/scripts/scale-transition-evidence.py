"""Independent arithmetic checks for sparse uploaded-surface transition witnesses."""
import math

def vector(v):
    assert len(v)==3 and all(isinstance(x,(int,float)) and math.isfinite(x) for x in v)
    return v

def dot(a,b): return sum(x*y for x,y in zip(a,b))
def sub(a,b): return [x-y for x,y in zip(a,b)]
def cross(a,b): return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]

def witness(origin,direction,distance,triangle):
    # Independent plane equation + edge half-spaces, rather than the core's
    # Moller-Trumbore implementation. This verifies the selected hit only,
    # not nearest-hit status or correctness of every unsaved triangle.
    assert len(triangle)==3
    a,b,c=[vector(p) for p in triangle]
    e=sub(b,a);f=sub(c,a);n=cross(e,f);area=math.sqrt(dot(n,n));assert area>0
    normal=[x/area for x in n];denom=dot(normal,direction);assert abs(denom)>1e-14
    expected=dot(normal,sub(a,origin))/denom
    assert math.isclose(expected,distance,abs_tol=.0001,rel_tol=1e-9),'witness plane distance'
    point=[x+d*distance for x,d in zip(origin,direction)]
    for x,y in [(a,b),(b,c),(c,a)]:
        edge=sub(y,x)
        assert dot(cross(edge,sub(point,x)),normal)>=-math.sqrt(dot(edge,edge))*.0001,'witness outside triangle'

def verify_transitions(r):
    assert r['measure_transitions'] and not r['transition_probe_pending']
    records=r['transitions'];pubs={p['publication']:p for p in r['publications']}
    counts=[r['transition_skipped_busy'],r['transition_skipped_view']]
    assert all(isinstance(x,(int,float)) and x>=0 and int(x)==x for x in counts)
    assert len(records)+sum(counts)==len(pubs),'unaccounted publication'
    assert len({p['publication'] for p in records})==len(records),'duplicate probe'
    if r['route']!='stationary':assert records,'no moving-route transition coverage'
    largest=0;changes=0;pairs=0
    for p in records:
        assert 'error' not in p,p.get('error')
        pub=pubs[p['publication']]
        assert p['previous_publication']==p['publication']-1
        assert p['width']==r['width'] and p['height']==r['height']
        assert r['frame_numbers'][0]-2<=p['view_frame']<=r['frame_numbers'][-1]
        assert 0<=p['view_seconds']<=p['publication_seconds']<=r['duration_requested_s']+.1
        assert 0<=p['view_age_ms']<=250 and math.isclose(p['view_age_ms'],(p['publication_seconds']-p['view_seconds'])*1000,abs_tol=.0001)
        assert math.isfinite(p['probe_ms']) and p['probe_ms']>=0
        origin=vector(p['camera_m']);rays=p['rays'];assert len(rays)==45
        ds=[];nh=0;nc=0
        for i,q in enumerate(rays):
            assert math.isclose(q['ndc_x'],-.9+(i%9)*.225,abs_tol=1e-12)
            assert math.isclose(q['ndc_y'],-.9+(i//9)*.45,abs_tol=1e-12)
            d=vector(q['direction']);assert math.isclose(dot(d,d),1,abs_tol=1e-8)
            a=q['before_m'];b=q['after_m']
            for t in [a,b]:assert t is None or (math.isfinite(t) and 0<=t<=6371000*8)
            both=a is not None and b is not None
            nc+=int((a is None)!=(b is None));nh+=int(both)
            ds.append(abs(a-b) if both else -1)
        maximum=max(0,max(ds));assert math.isclose(maximum,p['max_sampled_displacement_m'],abs_tol=1e-8)
        assert nh==p['both_hit_count'] and nc==p['hit_change_count']
        wi=p['witness_index'];assert wi==(-1 if nh==0 else ds.index(maximum))
        if wi>=0:
            for side in ['before','after']:witness(origin,rays[wi]['direction'],rays[wi][side+'_m'],p[side+'_triangle_m'])
        if pub['created']==0:assert maximum==0 and nc==0,'unchanged components changed surface'
        largest=max(largest,maximum);changes+=nc;pairs+=nh
    return {'measured_publications':len(records),'skipped_busy':counts[0],'skipped_view':counts[1],
            'paired_ray_hits':pairs,'hit_changes':changes,'max_sampled_displacement_m':largest,
            'max_probe_ms':max((p['probe_ms'] for p in records),default=0)}
