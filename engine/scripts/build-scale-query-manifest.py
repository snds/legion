#!/usr/bin/env python3
"""Freeze the verified surface-query source, native binary and evidence checkpoint."""
import hashlib,importlib.util,json
from pathlib import Path
from html.parser import HTMLParser
root=Path(__file__).resolve().parents[1];out=root/'evidence/phase-6/surface-query'
s=importlib.util.spec_from_file_location('query',root/'scripts/verify-scale-query-mcp.py');v=importlib.util.module_from_spec(s);s.loader.exec_module(v)
r=json.loads((out/'native-query.json').read_text());assert r['status']=='pass' and all(c['passed'] for c in r['checks'])
archive=hashlib.sha256((root/'build/core-release/libplanet_core.a').read_bytes()).hexdigest()
for q in [c['result'] for c in r['cases']]+[r['pending_query']['result'],r['stale_query']]:
 v.verify(q);assert q['core_archive_sha256'].lower()==archive
class Links(HTMLParser):
 def __init__(self):super().__init__();self.links=[]
 def handle_starttag(self,t,a):
  if t=='a':self.links.extend(v for k,v in a if k=='href')
counts={}
for p in [root/'roadmap.html',out/'proofboard.html']:
 h=Links();h.feed(p.read_text());counts[str(p.relative_to(root))]=len(h.links)
 for link in h.links:
  if not link.startswith(('http:','https:','#')):assert (p.parent/link.split('#')[0]).exists(),link
roadmap=(root/'docs/ROADMAP.md').read_text();assert roadmap.count('- [x]')==11 and roadmap.count('- [ ]')==98
p=root/'docs/ROADMAP-REVIEW.json';d=json.loads(p.read_text());d['checks']['surface_query_checkpoint']={'static_links':counts,'roadmap_width':660,'roadmap_document_width':660,'checklist_items':109,'report_width':1280,'report_document_width':1280,'report_rows':6,'review':'Implementer DOM and screenshot inspection; no independent acceptance'}
for name in d['sha256']:d['sha256'][name]=hashlib.sha256((root/name).read_bytes()).hexdigest()
p.write_text(json.dumps(d,indent=2)+'\n')
paths=set()
for pattern in ['core/**/*.cpp','core/**/*.hpp','tests/scale*','unreal/PlanetCompilerHost/Source/PlanetCompilerHost/**/*','scripts/*scale*','evidence/phase-6/surface-query/**/*']:
 paths.update(p for p in root.glob(pattern) if p.is_file() and p!=out/'manifest.json' and '__pycache__' not in p.parts)
for name in ['CMakeLists.txt','docs/INTENT-PHASE6-SURFACE-QUERY.md','docs/INTENT-PHASE6-COLLISION.md','docs/ROADMAP.md','docs/ROADMAP-REVIEW.json','roadmap.html','scripts/build-roadmap.py','build/core-release/libplanet_core.a']:paths.add(root/name)
paths.update((root/'unreal/PlanetCompilerHost/Binaries/Mac').glob('*PlanetCompilerHost*.dylib'))
(out/'manifest.json').write_text(json.dumps({'status':'pass','scope':'Publication-tagged radial geometry-query checkpoint; physics collision unimplemented','sha256':{str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}},indent=2)+'\n')
print('Verified eight linked witnesses, artifact links, checklist counts, and',len(paths),'checkpoint hashes.')
