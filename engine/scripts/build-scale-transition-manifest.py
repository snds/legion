#!/usr/bin/env python3
"""Bind the completed transition baseline to its current source and native binary."""
import hashlib,importlib.util,json
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'evidence/phase-6/transitions'
s=importlib.util.spec_from_file_location('verifier',root/'scripts/verify-scale-flight-mcp.py');v=importlib.util.module_from_spec(s);s.loader.exec_module(v)
summary=json.loads((out/'summary.json').read_text())
assert summary['status']=='pass' and set(summary['routes'])=={'stationary','descent','edge','corner','pole'}
archive=hashlib.sha256((root/'build/core-release/libplanet_core.a').read_bytes()).hexdigest()
for name in summary['routes']:
 r=json.loads((out/(name+'.json')).read_text());v.verify(r);v.verify_publications(r);v.transition.verify_transitions(r)
 assert r['core_archive_sha256'].lower()==archive
 assert json.loads((out/(name+'-geometry.json')).read_text())['matches']
paths=set()
for pattern in ['core/**/*.cpp','core/**/*.hpp','tests/scale*','unreal/PlanetCompilerHost/Source/PlanetCompilerHost/**/*.cpp','unreal/PlanetCompilerHost/Source/PlanetCompilerHost/**/*.h','unreal/PlanetCompilerHost/Source/PlanetCompilerHost/**/*.inc','scripts/*scale*','evidence/phase-6/transitions/**/*']:
 paths.update(p for p in root.glob(pattern) if p.is_file() and p!=out/'manifest.json' and '__pycache__' not in p.parts)
for name in ['CMakeLists.txt','docs/INTENT-PHASE6.md','docs/INTENT-PHASE6-SEAMS.md','docs/ROADMAP.md','docs/ROADMAP-REVIEW.json','roadmap.html','scripts/build-roadmap.py','build/core-release/libplanet_core.a','unreal/PlanetCompilerHost/Source/PlanetCompilerHost/PlanetCompilerHost.Build.cs']:
 paths.add(root/name)
binaries=list((root/'unreal/PlanetCompilerHost/Binaries/Mac').glob('*PlanetCompilerHost*.dylib'));assert binaries;paths.update(binaries)
hashes={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
(out/'manifest.json').write_text(json.dumps({'status':'pass','scope':'Completed five-route sparse transition measurement baseline; seams and visual/collision acceptance remain open','sha256':hashes},indent=2)+'\n')
print(f'Verified five linked route records; wrote {len(hashes)} checkpoint hashes.')
