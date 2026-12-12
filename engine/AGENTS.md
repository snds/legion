# Planet Compiler

Personal-solo, independent native experiment authorized by Sean. Load the canonical rules from the sibling `workspace/AGENTS.md`. Durable project state is in `workspace/07-projects/13-legion/docs/planet-lab-independent/SESSION-STATE.md`.

All implementation stays inside this repository. Do not change Legion or its independent browser prototype as part of native work. Preserve existing work.

The portable C++20 core owns deterministic algorithms and tests. Unreal is a rendering/editor host. MCP is the editor control interface; heavy compilation must run outside the editor game thread with bounded start/status/result calls.

Do not describe this development scaffold as a geology generator. Check `evidence/setup-report.json` for executed checks. Preserve the original high-resolution reference and adversarial review requirements before claiming visual fidelity.

Use `python3 scripts/doctor.py`, `scripts/build-unreal.sh`, and `scripts/launch-unreal.sh`. Xcode selection is per process. MCP binds to 127.0.0.1:8765 and is configured only for this repository. Never expose it beyond localhost.

Maintain the living roadmap at `docs/ROADMAP.md` and rebuild `roadmap.html` with `python3 scripts/build-roadmap.py` after meaningful implementation/review checkpoints or scope/status changes. Update current focus, dated change log, checklist and evidence links; distinguish tested experiments from production and human acceptance. Preserve these stable paths. The canonical workspace handoff links to this artifact.
