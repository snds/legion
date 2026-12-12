#!/usr/bin/env python3
"""Verify the uploaded-seam checkpoint and compare frozen transition records."""
import hashlib, importlib.util, json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'evidence/phase-6/seams'
spec=importlib.util.spec_from_file_location('flight',ROOT/'scripts/verify-scale-flight-mcp.py')
v=importlib.util.module_from_spec(spec);spec.loader.exec_module(v)

def audit(a):
    assert a['matches'] and a['shared_upload_positions_exact']
    assert a['maximum_shared_upload_gap_cm']==0
    count=a['shared_vertex_comparisons']
    assert isinstance(count,(int,float)) and 0<count<=384*100000 and int(count)==count
    assert a['registered_components']<=768


def main():
    summary=json.loads((OUT/'flight/summary.json').read_text())
    routes=('stationary','descent','edge','corner','pole')
    assert summary['status']=='pass' and set(summary['routes'])==set(routes)
    archive=hashlib.sha256((ROOT/'build/core-release/libplanet_core.a').read_bytes()).hexdigest()
    findings={};records=[];rows=[]
    for name in routes:
        r=json.loads((OUT/f'flight/{name}.json').read_text());v.verify(r);v.verify_publications(r)
        assert r['core_archive_sha256'].lower()==archive
        stats=v.transition.verify_transitions(r)
        a=json.loads((OUT/f'flight/{name}-geometry.json').read_text());audit(a)
        old=json.loads((ROOT/f'evidence/phase-6/transitions/{name}.json').read_text())
        baseline=v.transition.verify_transitions(old)
        records.append(r)
        # A diagnostic count, not a universal leak detector: shallow grazing rays
        # can legitimately have long travel distances. Keep raw records linked.
        large_pairs=sum(q['before_m'] is not None and q['after_m'] is not None and abs(q['before_m']-q['after_m'])>1e6 for p in r['transitions'] for q in p['rays'])
        findings[name]={**stats,'million_metre_pair_changes':large_pairs,'baseline_max_ray_change_m':baseline['max_sampled_displacement_m'],'average_callbacks_per_second':r['average_fps'],'shared_vertex_comparisons':a['shared_vertex_comparisons'],'maximum_shared_upload_gap_cm':a['maximum_shared_upload_gap_cm']}
        rows.append(f'<tr><th scope="row">{name.title()}</th><td>{stats["measured_publications"]}</td><td>{stats["hit_changes"]}</td><td>{baseline["max_sampled_displacement_m"]:,.3f}</td><td>{stats["max_sampled_displacement_m"]:,.3f}</td><td>{r["average_fps"]:.2f}</td></tr>')
    cadence=sum(len(r['render_times_s'])-1 for r in records)/sum(r['render_times_s'][-1]-r['render_times_s'][0] for r in records)
    report={'status':'pass','scope':'Exact shared native uploaded positions and sparse transition comparison; not GPU raster, visual motion or collision acceptance','core_archive_sha256':archive,'weighted_callbacks_per_second':cadence,'max_callback_interval_ms':max(r['max_frame_ms'] for r in records),'routes':findings}
    (OUT/'findings.json').write_text(json.dumps(report,indent=2)+'\n')
    links=''.join(f'<li>{n.title()}: <a href="flight/{n}.json">flight record</a> · <a href="flight/{n}-geometry.json">uploaded geometry audit</a></li>' for n in routes)
    (OUT/'proofboard.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Planetary shared-border checks</title><style>body{margin:0;background:#f5f3ec;color:#202b2b;font:17px/1.6 system-ui}main{max-width:1000px;margin:auto;padding:2rem}h1{font-size:2.5rem;line-height:1.15}h2{margin-top:2.5rem}a{color:#285650}a:focus-visible{outline:3px solid #285650;outline-offset:3px}p{max-width:75ch}.table{overflow:auto}table{width:100%;border-collapse:collapse;font-size:.9rem}th,td{text-align:left;padding:.7rem;border-bottom:1px solid #bbbeb4}td{font-variant-numeric:tabular-nums}@media(max-width:700px){main{padding:1rem}h1{font-size:2rem}}</style><main><p>MILESTONE A · SHARED BORDERS</p><h1>One shared position at every patch border.</h1><p>All five native audits reconstruct exactly matching shared world positions from component transforms and float local coordinates. Patch origins use a compatible lattice; each shared vertex uses the precision of its coarsest incident patch. No skirts or wider ray tolerances conceal gaps.</p><p>Thirteen portable suites pass in both Debug and Release, including cube edges, corners, mixed detail and minimum/maximum detail settings. The original leaking junction ray now hits. On eight declared poses the largest near-camera position-conversion error was 3.24 mm; the global maximum was 0.113 m. These measure upload rounding, not terrain approximation.</p>'''+f'<p>The five 20-second flights averaged <strong>{cadence:.2f} render callbacks/second</strong>; longest callback interval: {report["max_callback_interval_ms"]:.2f} ms. This is not GPU presentation FPS.</p>'+'''<div class="table" tabindex="0" role="region" aria-label="Route comparison, scroll horizontally if needed"><table><thead><tr><th>Route</th><th>Replacements</th><th>Hit/miss changes</th><th>Earlier largest ray change, m</th><th>Current largest ray change, m</th><th>Callbacks/s</th></tr></thead><tbody>'''+''.join(rows)+'''</tbody></table></div><p>Ray changes are distances along frozen camera rays, not vertical ground motion. The stationary control has no replacements. Different publication times mean these runs are comparisons, not identical-frame experiments.</p><h2>What this establishes</h2><p>Shared native upload coordinates agree exactly in the measured partitions. Sparse ray probes compare old and new surfaces, with independent plane/edge checks of the largest-change witnesses. They cannot certify the entire screen, GPU rasterization, lighting continuity or smooth motion. Collision and visual acceptance remain separate. Earlier failed recordings and the 45 ms timing outlier remain preserved.</p><h2>Review the evidence</h2><ul>'''+links+'''</ul><p><a href="findings.json">Measured findings</a> · <a href="../transitions/proofboard.html">Preserved transition baseline</a> · <a href="../../../roadmap.html#current-focus">Living roadmap</a></p></main>''')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
