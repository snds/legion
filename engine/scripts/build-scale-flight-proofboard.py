#!/usr/bin/env python3
"""Render measured flight cadence and its limitations directly from retained evidence."""
import html,json,math
from pathlib import Path
root=Path(__file__).resolve().parents[1];folder=root/'evidence/phase-6/flight'
summary=json.loads((folder/'summary.json').read_text());sections=[]
for name,s in summary['routes'].items():
 r=json.loads((folder/(name+'.json')).read_text());t=r['render_times_s'];dt=[(b-a)*1000 for a,b in zip(t,t[1:])]
 # Bucket maximum, preserving spikes rather than smoothing them away.
 stride=max(1,math.ceil(len(dt)/800));values=[max(dt[i:i+stride]) for i in range(0,len(dt),stride)]
 ceiling=max(20,max(values)*1.05);points=' '.join(f'{i/max(1,len(values)-1)*1000:.1f},{200-v/ceiling*180:.1f}' for i,v in enumerate(values))
 target=200-16.6667/ceiling*180
 sections.append(f'''<section><h2>{name.title()}</h2><p><strong>{s['average_fps']:.1f} FPS</strong> average · p95 {s['p95_frame_ms']:.2f} ms · p99 {s['p99_frame_ms']:.2f} ms · slowest {s['max_frame_ms']:.2f} ms</p>
 <p>{s['frames']:,} render callbacks at {s['width']} × {s['height']}; {s['publications_during_flight']} terrain replacements.</p>
 <svg viewBox="0 0 1000 220" role="img" aria-label="Frame intervals over this 20-second flight. Peaks show slower frames."><line x1="0" y1="{target:.1f}" x2="1000" y2="{target:.1f}" stroke="#bc9279" stroke-dasharray="5 5"/><polyline points="{points}" fill="none" stroke="#c3d6b8" stroke-width="2"/></svg>
 <p class="small">Left to right: 20 seconds. Higher peaks are slower frames. Dashed line: 16.67 ms (60 FPS). Vertical range: 0–{ceiling:.1f} ms. Each plotted bucket retains its slowest frame.</p>
 <details><summary>Show the recorded camera and frame data</summary><p>Maximum distance from the camera position used to prepare the displayed terrain: {s['max_camera_distance_from_committed_m']:,.0f} m. This is a scheduling diagnostic, not a certified visual-error measurement.</p><a href="{name}.json">Original timestamps and camera samples</a></details></section>''')
visual=''
if (folder/'visual-descent.json').exists():
 v=json.loads((folder/'visual-descent.json').read_text());visual='<section><h2>Descent checkpoints</h2><p>Separate visual run. Screenshot capture perturbs cadence, so this run is excluded from the FPS measurements.</p>'
 for f in v['captures']:visual+=f'<figure><img src="{f["file"]}" alt="Native descent at {f["elapsed_s"]:.1f} seconds"><figcaption>{f["elapsed_s"]:.1f} seconds</figcaption></figure>'
 visual+='</section>'
(folder/'proofboard.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Planetary flight measurements</title><style>body{margin:0;background:#101311;color:#e9ede7;font:17px/1.55 system-ui}main{max-width:1100px;margin:auto;padding:40px 24px}h1{font-size:clamp(30px,5vw,50px);line-height:1.1}h2{margin-bottom:8px}p{max-width:900px}section{margin:52px 0}a{color:#c3d6b8}strong{font-size:1.15em}.small,figcaption{font-size:14px;color:#c9d0c5}svg,img{width:100%;height:auto}figure{margin:24px 0}summary{cursor:pointer}</style><main><p class="small">PHASE SIX · SYNTHETIC GLOBE · SAFE RECORDED EVIDENCE</p><h1>Planetary flight, measured</h1><p>These five automatic routes ran in the native Unreal editor on this Mac. Each measured interval lasts 20 seconds, after warmup. No screenshots were requested during measurement.</p><p><strong>What FPS means here:</strong> cadence of the bound viewport's render-thread post-view-family callbacks. This does not measure GPU completion, monitor presentation, or display scan-out. It includes the editor and its current pacing limits; it is not a shipping-game benchmark.</p><p>Terrain remains capped at 384 patches. Collision, streaming, certified screen-space error and continuous visual acceptance remain open. Smooth frame cadence alone does not prove correct terrain or seamless detail transitions.</p><a href="summary.json">Verified measurement summary</a> · <a href="../proofboard.html">Initial globe review</a>'''+'\n'.join(sections)+visual+'''<footer><p>Not checked here: GPU timings, 10 m landings, collision continuity, other hardware, independent adversarial visual acceptance. Raw data is retained so reported averages and percentiles can be recalculated.</p></footer></main></html>''')
