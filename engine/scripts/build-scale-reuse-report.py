#!/usr/bin/env python3
"""Compare retained baseline and reuse flights; emit reviewable measured results."""
import json,math,html
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'evidence/phase-6/reuse'
old=root/'evidence/phase-6/flight';summary=json.loads((out/'summary.json').read_text());baseline=json.loads((old/'summary.json').read_text())
assert summary['status']==baseline['status']=='pass'
identity=json.loads((out/'identity.json').read_text());assert identity['status']=='pass'
def percentile(a,p=.95):return sorted(a)[math.ceil(len(a)*p)-1] if a else None
rows=[];report={'status':'pass','measurement':'render-thread callback cadence; not GPU presentation','routes':{}}
for name,new in summary['routes'].items():
 prior=baseline['routes'][name];raw=json.loads((out/(name+'.json')).read_text());pubs=raw['publications']
 audit=json.loads((out/(name+'-geometry.json')).read_text());assert audit['matches']
 r={'average_fps_before':prior['average_fps'],'average_fps_after':new['average_fps'],
 'max_frame_ms_before':prior['max_frame_ms'],'max_frame_ms_after':new['max_frame_ms'],
 'p99_frame_ms_before':prior['p99_frame_ms'],'p99_frame_ms_after':new['p99_frame_ms'],
 'max_camera_gap_m_before':prior['max_camera_distance_from_committed_m'],'max_camera_gap_m_after':new['max_camera_distance_from_committed_m'],
 'publications':len(pubs),'created_components':sum(p['created'] for p in pubs),'reused_components':sum(p['reused'] for p in pubs),
 'p95_request_to_publication_ms':percentile([p['request_to_publication_ms'] for p in pubs]),
 'p95_worker_ms':percentile([p['worker_ms'] for p in pubs]),'p95_upload_wall_ms':percentile([p['upload_wall_ms'] for p in pubs]),
 'p95_committed_camera_age_ms':percentile([v['committed_camera_age_ms'] for v in raw['views']])}
 report['routes'][name]=r
 rows.append(f'<tr><th scope="row">{name.title()}</th><td>{prior["average_fps"]:.1f} → {new["average_fps"]:.1f}</td><td>{prior["p99_frame_ms"]:.2f} → {new["p99_frame_ms"]:.2f}</td><td>{prior["max_camera_distance_from_committed_m"]:,.0f} → {new["max_camera_distance_from_committed_m"]:,.0f}</td></tr>')
def aggregate(folder):
 records=[json.loads((folder/(n+'.json')).read_text()) for n in summary['routes']]
 return sum(len(r['render_times_s'])-1 for r in records)/sum(r['render_times_s'][-1]-r['render_times_s'][0] for r in records)
report['average_fps_before']=aggregate(old);report['average_fps_after']=aggregate(out)
report['worst_interval_ms_before']=max(r['max_frame_ms'] for r in baseline['routes'].values())
report['worst_interval_ms_after']=max(r['max_frame_ms'] for r in summary['routes'].values())
(out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n')
parts=[]
for folder in ['edge-repeat-1','edge-repeat-2']:
    r=json.loads((out/folder/'summary.json').read_text());assert r['status']=='pass'
    e=r['routes']['edge'];parts.append(f'<p>Edge follow-up {folder[-1]}: {e["average_fps"]:.1f} callbacks/s; longest interval {e["max_frame_ms"]:.2f} ms. <a href="{folder}/edge.json">Retained run</a>. These repeats did not reproduce the 45 ms outlier and do not erase it.</p>')
for n,r in report['routes'].items():
 details='No replacements during the stationary control.' if not r['publications'] else f'{r["publications"]} replacements; {r["created_components"]:,} components created; {r["reused_components"]:,} resident components reused. p95 request-to-publication: {r["p95_request_to_publication_ms"]:.1f} ms; worker: {r["p95_worker_ms"]:.1f} ms; upload wall time: {r["p95_upload_wall_ms"]:.1f} ms. These percentiles are separate distributions, not additive. Upload times cover component creation/submission, not GPU transfer completion.'
 parts.append(f'<h2>{n.title()}</h2><p>{details}</p><p><a href="{n}.json">Recorded flight</a> · <a href="{n}-geometry.json">Native geometry audit</a></p>')
(out/'proofboard.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Planetary terrain reuse</title><style>body{margin:0;background:#f5f3ec;color:#202b2b;font:17px/1.6 system-ui}main{max-width:1000px;margin:auto;padding:2rem}h1{font-size:2.6rem;line-height:1.15}h2{margin-top:2.5rem}a{color:#285650}table{border-collapse:collapse;width:100%;font-size:.9rem}th,td{text-align:left;padding:.8rem;border-bottom:1px solid #bbbeb4}.table{overflow:auto}p{max-width:75ch}img{width:100%;height:auto}figure{margin:2rem 0}figcaption{font-size:.9rem}</style><main><p>MILESTONE A · MEASURED INCREMENT</p><h1>Reuse the terrain that is already there.</h1><p>The same five 20-second routes ran at 2027 × 1090. Numbers measure viewport render-thread callback cadence, not GPU presentation or production FPS. Earlier evidence remains unchanged. This sequential comparison is not a randomized hardware benchmark.</p>'''+f'<p>Weighted average: <strong>{report["average_fps_before"]:.1f} → {report["average_fps_after"]:.1f} callbacks/second</strong>.</p><p><strong>Tail regression remains:</strong> longest interval {report["worst_interval_ms_before"]:.1f} → {report["worst_interval_ms_after"]:.1f} ms. This needs investigation; improved averages and p99 do not erase a slower outlier.</p>'+'''<p>Camera gap is distance from the camera used to prepare displayed terrain. It is not pixel error, clearance or collision error. Geometry audits compare actual committed native vertices, normals and triangles with the compiler output.</p><div class="table"><table><thead><tr><th>Route</th><th>Average cadence<br>before → after</th><th>p99 interval, ms<br>before → after</th><th>Maximum camera gap, m<br>before → after</th></tr></thead><tbody>'''+''.join(rows)+'''</tbody></table></div><h2>Unchanged geometry stays resident</h2><p>The native repeat-pose check retained all 384 actual component identities, with zero new uploads or retirements. Core checks reject reuse when positions, origins, normals, colors, boundary keys, triangle order or vertex count change. Tile identity alone never authorizes reuse.</p><p><a href="identity.json">Component identity evidence</a> · <a href="comparison.json">Computed comparison</a> · <a href="../../../roadmap.html">Living roadmap</a></p>'''+''.join(parts)+'''<h2>Native checkpoints</h2><p>Separate discrete run, excluded from flight timing. These stills do not establish continuous transition quality.</p><figure><img src="discrete-final/crater-low.png" alt="Crater reference rings from the low camera"><figcaption>Crater low view: coarse marking aliasing remains.</figcaption></figure><figure><img src="discrete-final/cube-corner.png" alt="Synthetic basin terrain at a cube corner"><figcaption>Cube corner: actual committed native surface.</figcaption></figure><p><a href="discrete-final/native-scale.json">Final 53-check lifecycle report</a> · <a href="discrete/README.md">Preserved failing harness run and correction</a> · <a href="checks/test-scale-reuse-evidence.py.log">Planted scheduling-failure checks</a></p><h2>Still open</h2><p>Collision, full streaming/cache, continuous visual transition acceptance, predictive scheduling and certified planetary pixel error. This increment reuses render components; it still recomputes the candidate geometry on the worker. A stationary camera's preparation age grows even when its geometry remains correct.</p></main></html>''')
print(json.dumps(report,indent=2))
