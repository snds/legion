#!/usr/bin/env python3
"""Build the phase-six review page from actual native capture metadata."""
import html
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
folder = ROOT / "evidence/phase-6"
report = json.loads((folder / "native-scale.json").read_text())
rows = []
for case in report["cases"]:
    s = case["status"]
    rows.append(f'''<section><h2>{html.escape(case['name'].replace('-', ' ').title())}</h2>
<p>{case['above_surface_m']:,.0f} m above the authored surface · {s['tiles']} patches ·
{s['build_ms']:.1f} ms preparation · {s['publication_elapsed_ms']:.0f} ms publication across editor ticks</p>
<a href="{case['file']}"><img src="{case['file']}" alt="Native Unreal capture: {html.escape(case['name'])}" loading="lazy"></a></section>''')
(folder / "proofboard.html").write_text('''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Planetary scale — native test globe</title>
<style>body{margin:0;background:#101311;color:#e9ede7;font:17px/1.6 system-ui,sans-serif}main{max-width:1200px;margin:auto;padding:48px 24px}h1{font-size:clamp(30px,5vw,56px);line-height:1.1;max-width:850px}h2{font-size:26px;margin-bottom:4px}p{max-width:900px;color:#c9d0c5}a{color:#b9dca8}section{margin:56px 0}img{display:block;width:100%;height:auto;margin-top:18px}small{color:#c9d0c5}nav{display:flex;gap:24px;flex-wrap:wrap}</style>
<main><small>PHASE SIX · NATIVE TEST FIXTURE</small><h1>A full-size globe with landmarks to follow</h1>
<p>6,371 km reference radius. One metre remains one metre from orbit to the surface.
Continental shapes, ridges, an elevated crater island and distance rings provide authored reference features.
Blue areas are colored terrain basins, not a separate water surface.</p>
<p>The north-pole crater rim is 16 km from its centre. Dark markings follow radii of 1, 5, 10, 25, 50 and 100 km.
Their appearance remains limited by mesh resolution; they are orientation aids, not precision rulers in these images.</p>
<p><strong>Initial scale milestone.</strong> These are actual Unreal viewport captures at discrete camera positions.
Continuous-flight stability, frame-rate acceptance, collision and disk streaming remain unproven or unimplemented.
Near-surface views reach the 384-patch budget. The coarse previous surface remains visible while its replacement is prepared.</p>
<nav><a href="native-scale.json">Capture measurements</a><a href="README.md">Review and controls</a>
<a href="initial-reference-review/native-scale.json">Preserved first review</a></nav>
''' + '\n'.join(rows) + '<footer>Original PNGs open at full resolution when selected. No generated imagery or retouched captures.</footer></main></html>\n')
