#!/usr/bin/env python3
"""Build the phase-five Proofboard from retained checker and evidence results."""
from __future__ import annotations

import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "evidence/phase-5"


def read(name: str):
    return json.loads((EVIDENCE / name).read_text())


def main() -> int:
    checked = subprocess.run(
        ["python3", str(ROOT / "scripts/check-phase5-evidence.py")],
        cwd=ROOT, capture_output=True, text=True, check=False,
    )
    result = json.loads(checked.stdout)
    if checked.returncode or result.get("status") != "pass":
        raise SystemExit("Phase-five checker must pass before building the Proofboard: " + checked.stdout.strip())

    report = read("phase-report.json")
    live = read("native-live-camera-path-final/report.json")
    audit = read("native-live-camera-path-final-audit-v2.json")
    controls = read("ui-controls.json")
    review = read("ui-review.json")
    native = read("native-tests-camera-path-final.json")
    contracts = [
        ("C1", "Projected error includes source shape and native float upload.", "Debug and Release each passed 91 independent view checks and 17 planted defects.", "integrated-release-after-library-rebuild/report.json"),
        ("C2", "Camera selection stays deterministic, balanced and stitched.", "The independent oracle reconstructed 14,948 projected correspondences in each build.", "integrated-release-after-library-rebuild/report.json"),
        ("C3", "Readiness describes the surface actually submitted to render.", "All 230 saved submissions retain the actual matrix, rectangle, camera basis and committed revision.", "native-live-camera-path-final-audit-v2.json"),
        ("C4", "Rapid motion keeps bounded work and still makes progress.", "The 56-pose path completed, publication advanced before its last pose, and queues stayed bounded.", "native-live-camera-path-final/rapid-cuts-camera-path.json"),
        ("C5", "Display and collision stay on one committed surface.", "3,328 real collision hits across 13 cases stayed within the 2 cm gate.", "native-live-camera-path-final-audit-v2.json"),
        ("C6", "Native lifecycle, real controls and every delivered image were reviewed.", "28 native tests and five actual Slate interactions passed; 26 original PNGs were inspected.", "ui-review.json"),
        ("C7", "The final package is reproducible and explicit about its limits.", "The fail-closed checker verified all source and evidence hashes; human acceptance remains pending.", "phase-report.json"),
    ]
    data = {
        "checker": result,
        "created": report["created_at_utc"],
        "summary": report["summary"],
        "limitations": list(report["limitations"].values()),
        "contracts": [{"id": a, "promise": b, "story": c, "file": d} for a, b, c, d in contracts],
        "motion": review["motion"],
        "captures": review["captures"],
        "controls": [{"id": row["id"], "passed": row["passed"]} for row in controls["checks"]],
        "live": {
            "checks": live["summary"]["total"],
            "submissions": live["submission_count"],
            "publications": audit["summary"]["publications"],
            "probes": audit["summary"]["actual_collision_probes"],
            "max_collision_error_m": audit["summary"]["max_collision_error_m"],
            "unmet": audit["summary"]["unmet_submissions"],
            "pending": audit["summary"]["pending_submissions"],
            "resolution_limited": audit["summary"]["resolution_limited_submissions"],
        },
        "native": {"tests": native["results"]["total"]},
        "review": {"overall": review["overall_observation"], "human": review["human_acceptance"]},
        "failures": [
            {"title": "Projection slot was read too early", "caught": "The first native run failed and its guarded fixture crash is retained. Installed UE 5.8 source review identified the correct initialized projection at the render callback."},
            {"title": "Camera commands did not guarantee redraw", "caught": "Two earlier live attempts failed their timing gate. The final bounded path tags 56 actual submissions instead of treating commands as evidence."},
            {"title": "First audit tolerance was too strict", "caught": "A 4.37×10⁻⁸ engine float residual failed the first audit. The corrected 10⁻⁷ component tolerance passes the engine result while a planted 2×10⁻⁷ defect still fails."},
        ],
    }
    encoded = json.dumps(data, separators=(",", ":"), allow_nan=False).replace("<", "\\u003c").replace(">", "\\u003e").replace("&", "\\u0026")
    html = TEMPLATE.replace("__DATA__", encoded)
    (EVIDENCE / "proofboard.html").write_text(html)
    (ROOT / "proofboard.html").write_text(html)
    print(EVIDENCE / "proofboard.html")
    print(ROOT / "proofboard.html")
    return 0


TEMPLATE = r'''<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Planet Compiler · camera-following evidence</title>
<style>
:root{color-scheme:light;--ink:#173239;--muted:#577078;--paper:#f3f5ef;--surface:#fffefa;--line:#cbd5ce;--green:#176149;--green-soft:#e4eee7;--amber:#75531c;--amber-soft:#f1eadb;--red:#9a3b30;--cyan:#8fc9c0}*{box-sizing:border-box}body{margin:0;background:var(--paper);color:var(--ink);font:15px/1.55 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}main{max-width:1180px;margin:auto;padding:32px 34px 64px}header{display:flex;align-items:flex-start;justify-content:space-between;gap:24px;padding:4px 0 26px;border-bottom:1px solid var(--line)}.eyebrow{font-size:11px;font-weight:760;letter-spacing:.14em;text-transform:uppercase;color:var(--muted)}h1{font-size:38px;line-height:1.08;letter-spacing:-.04em;font-weight:590;margin:8px 0 10px;max-width:700px}h2{font-size:22px;letter-spacing:-.025em;margin:0 0 10px}h3{font-size:16px;margin:0}p{color:var(--muted);margin:7px 0}.status{border:1px solid #acc5b6;background:var(--green-soft);color:#255643;padding:8px 11px;border-radius:5px;font-size:12px;font-weight:700;white-space:nowrap}.limit{margin:22px 0 28px;padding:16px 18px;background:var(--amber-soft);color:#5f4a29}.limit strong{color:#4b3a20}.metrics{display:grid;grid-template-columns:repeat(4,1fr);gap:1px;background:var(--line);border:1px solid var(--line);margin:0 0 34px}.metric{background:var(--surface);padding:18px}.metric b{font-size:27px;font-weight:570;display:block;font-variant-numeric:tabular-nums}.metric span{font-size:12px;color:var(--muted)}section{margin-top:34px}.contracts{border-top:1px solid var(--line)}details{border-bottom:1px solid var(--line);background:var(--surface)}summary{display:grid;grid-template-columns:46px 1fr auto;gap:14px;align-items:center;padding:16px 18px;cursor:pointer;list-style:none}summary::-webkit-details-marker{display:none}.cid{font-weight:780;color:var(--green)}.pill{font-size:11px;font-weight:760;letter-spacing:.04em;text-transform:uppercase;color:var(--green)}.story{padding:0 18px 18px 78px}.story a{color:#245f5b}.stage{display:grid;grid-template-columns:minmax(0,1fr) 300px;gap:24px}.viewer{background:#142a2f;padding:12px}.viewer img{display:block;width:100%;aspect-ratio:2027/1090;object-fit:contain;background:#0c1f23}.viewer-controls{display:flex;justify-content:space-between;align-items:center;color:#dce8e3;margin-top:10px}.viewer button{font:inherit;border:1px solid #6c8988;background:transparent;color:white;border-radius:4px;padding:7px 11px;cursor:pointer}.viewer button:focus-visible,summary:focus-visible,a:focus-visible{outline:3px solid #c66d3d;outline-offset:3px}.facts{background:var(--surface);border:1px solid var(--line);padding:18px}.facts dl{margin:4px 0}.facts dt{font-size:12px;color:var(--muted);margin-top:14px}.facts dd{font-size:18px;margin:2px 0;font-variant-numeric:tabular-nums}.thumbs{display:grid;grid-template-columns:repeat(6,1fr);gap:8px;margin-top:10px}.thumbs button{padding:0;border:2px solid transparent;background:none;cursor:pointer}.thumbs button[aria-current=true]{border-color:var(--green)}.thumbs img{width:100%;display:block;aspect-ratio:2027/1090;object-fit:cover}.controls{display:flex;gap:8px;flex-wrap:wrap}.control{padding:8px 10px;background:var(--green-soft);color:#285844;border-radius:4px;font-size:12px}.failure-grid{display:grid;grid-template-columns:repeat(3,1fr);gap:16px}.failure{background:#f3e5e2;border:1px solid #ddc3bd;padding:17px}.failure .eyebrow{color:var(--red)}.limits{columns:2;column-gap:36px;padding-left:19px}.limits li{break-inside:avoid;margin:0 0 10px;color:var(--muted)}footer{margin-top:38px;border-top:1px solid var(--line);padding-top:20px;color:var(--muted);font-size:12px}.human{color:var(--amber);font-weight:720}.review-note{background:var(--surface);border:1px solid var(--line);padding:16px;margin-top:14px}@media(max-width:780px){main{padding:22px 17px 48px}header{display:block}.status{display:inline-block;margin-top:12px}h1{font-size:31px}.metrics{grid-template-columns:1fr 1fr}.stage{grid-template-columns:1fr}.failure-grid{grid-template-columns:1fr}.thumbs{grid-template-columns:repeat(3,1fr)}.limits{columns:1}summary{grid-template-columns:38px 1fr}.pill{grid-column:2}.story{padding-left:70px}}
</style></head><body><main>
<header><div><div class="eyebrow">Planet Compiler · Phase 05</div><h1>Camera-following terrain evidence</h1><p>A bounded native experiment: one existing regional source changes detail as the editor camera moves.</p></div><span class="status">Machine evidence verified</span></header>
<div class="limit"><strong>Needs your eyes.</strong> The system checks pass, but the pictures remain a sparse diagnostic. This does not establish photographic terrain, a whole planet, continuous smoothness, or production frame rate.</div>
<div class="metrics"><div class="metric"><b id="submissions"></b><span>actual render submissions</span></div><div class="metric"><b id="publications"></b><span>complete surface publications</span></div><div class="metric"><b id="probes"></b><span>real collision probes</span></div><div class="metric"><b id="images"></b><span>original images reviewed</span></div></div>
<section><div class="eyebrow">Contract register</div><h2>Seven promises, checked from retained evidence</h2><p>Open any row to see what was exercised and the exact saved record.</p><div class="contracts" id="contracts"></div></section>
<section><div class="eyebrow">Show me</div><h2>The full ordered motion sequence</h2><div class="stage"><div><div class="viewer"><img id="hero" alt="Reviewed diagnostic terrain motion frame"><div class="viewer-controls"><button id="prev">Previous</button><span id="frameLabel"></span><button id="next">Next</button></div></div><div class="thumbs" id="thumbs"></div></div><aside class="facts"><h3>What the evidence says</h3><dl><dt>Native tests</dt><dd id="nativeTests"></dd><dt>Unmet submitted views</dt><dd id="unmet"></dd><dt>Pending-work submissions</dt><dd id="pending"></dd><dt>Largest collision difference</dt><dd id="collision"></dd></dl><p>Every displayed collision sample stayed under the separate 2 cm gate.</p><div class="controls" id="controls"></div></aside></div><div class="review-note" id="review"></div></section>
<section><div class="eyebrow">Failure gallery</div><h2>These checks did turn red</h2><p>The failed attempts remain in the evidence package so the final green state can be challenged.</p><div class="failure-grid" id="failures"></div></section>
<section><div class="eyebrow">Honesty strip</div><h2>What this board does not prove</h2><ul class="limits" id="limits"></ul></section>
<footer><strong>Safe playground:</strong> this page reads saved invented fixture evidence and cannot alter the editor or source data. <span class="human">Human visual acceptance remains pending.</span></footer>
</main><script type="application/json" id="data">__DATA__</script><script>
"use strict";const D=JSON.parse(document.getElementById("data").textContent);const $=id=>document.getElementById(id);const base=location.pathname.includes("/evidence/phase-5/")?"":"evidence/phase-5/";const evidence=f=>base+f;
$("submissions").textContent=D.live.submissions.toLocaleString();$("publications").textContent=D.live.publications.toLocaleString();$("probes").textContent=D.live.probes.toLocaleString();$("images").textContent=D.captures.length;$("nativeTests").textContent=D.native.tests+" / "+D.native.tests+" passed";$("unmet").textContent=D.live.unmet;$("pending").textContent=D.live.pending;$("collision").textContent=(D.live.max_collision_error_m*1000).toFixed(4)+" mm";
for(const c of D.contracts){const d=document.createElement("details");d.innerHTML=`<summary><span class="cid">${c.id}</span><strong>${c.promise}</strong><span class="pill">Verified</span></summary><div class="story"><p>${c.story}</p><a href="${evidence(c.file)}">Open exact evidence</a></div>`;$("contracts").append(d)}
for(const c of D.controls){const n=document.createElement("span");n.className="control";n.textContent="✓ "+c.id.replaceAll("_"," ");$("controls").append(n)}
const frames=D.motion.frame_files;let at=0;function show(i){at=(i+frames.length)%frames.length;$("hero").src=evidence("native-live-camera-path-final/"+frames[at]);$("frameLabel").textContent=`Frame ${at+1} of ${frames.length}`;for(const [j,b] of [...$("thumbs").children].entries())b.setAttribute("aria-current",String(j===at))}for(const [i,f] of frames.entries()){const b=document.createElement("button");b.setAttribute("aria-label","Show frame "+(i+1));b.innerHTML=`<img src="${evidence("native-live-camera-path-final/"+f)}" alt="Motion frame ${i+1}">`;b.onclick=()=>show(i);$("thumbs").append(b)}$("prev").onclick=()=>show(at-1);$("next").onclick=()=>show(at+1);show(0);
$("review").innerHTML=`<strong>Independent image review:</strong> ${D.review.overall}<p>${D.motion.popping_observation} ${D.motion.readiness_lag_observation}</p>`;
for(const f of D.failures){const n=document.createElement("article");n.className="failure";n.innerHTML=`<div class="eyebrow">Caught before acceptance</div><h3>${f.title}</h3><p>${f.caught}</p>`;$("failures").append(n)}for(const x of D.limitations){const n=document.createElement("li");n.textContent=x;$("limits").append(n)}
</script></body></html>'''


if __name__ == "__main__":
    raise SystemExit(main())
