#!/usr/bin/env python3
"""Freeze a completed collision checkpoint; never relabel a later native binary."""
import hashlib,json
from pathlib import Path
from html.parser import HTMLParser
root=Path(__file__).resolve().parents[1];out=root/'evidence/phase-6/collision'
target=out/'manifest.json'
if target.exists():raise FileExistsError('Keep the frozen collision checkpoint; use a new evidence directory')
findings=json.loads((out/'findings.json').read_text());assert findings['status']=='pass'
archive=hashlib.sha256((root/'build/core-release/libplanet_core.a').read_bytes()).hexdigest()
assert findings['core_archive_sha256']==archive
class Links(HTMLParser):
 def __init__(self):super().__init__();self.links=[]
 def handle_starttag(self,t,a):
  if t=='a':self.links.extend(v for k,v in a if k=='href')
for p in [root/'roadmap.html',out/'proofboard.html']:
 h=Links();h.feed(p.read_text())
 for link in h.links:
  if not link.startswith(('http:','https:','#')):assert (p.parent/link.split('#')[0]).exists(),link
roadmap=(root/'docs/ROADMAP.md').read_text();assert roadmap.count('- [x]')==12 and roadmap.count('- [ ]')==97
paths=set()
for pattern in ['core/**/*.cpp','core/**/*.hpp','tests/scale*','unreal/PlanetCompilerHost/Source/PlanetCompilerHost/**/*','scripts/*scale*','evidence/phase-6/collision/**/*']:
 paths.update(p for p in root.glob(pattern) if p.is_file() and p!=target and '__pycache__' not in p.parts)
for name in ['CMakeLists.txt','docs/INTENT-PHASE6-COLLISION.md','docs/ROADMAP.md','docs/ROADMAP-REVIEW.json','roadmap.html','scripts/build-roadmap.py','build/core-release/libplanet_core.a']:paths.add(root/name)
binaries=list((root/'unreal/PlanetCompilerHost/Binaries/Mac').glob('*PlanetCompilerHost*.dylib'));assert len(binaries)==1
paths.update(binaries)
target.write_text(json.dumps({'status':'pass','scope':findings['scope'],'sha256':{str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}},indent=2)+'\n')
print('Frozen collision source, native binary, evidence and review artifact:',len(paths),'hashes')
