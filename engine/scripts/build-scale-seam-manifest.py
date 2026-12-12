import hashlib,json,re
from pathlib import Path
from html.parser import HTMLParser
root=Path(__file__).resolve().parents[1];out=root/'evidence/phase-6/seams'
archive=hashlib.sha256((root/'build/core-release/libplanet_core.a').read_bytes()).hexdigest()
assert json.loads((out/'findings.json').read_text())['core_archive_sha256']==archive, 'Historical seam checkpoint: current archive changed; do not rewrite it'
class Links(HTMLParser):
 def __init__(self):super().__init__();self.links=[]
 def handle_starttag(self,t,a):
  if t=='a':self.links.extend(v for k,v in a if k=='href')
counts={}
for p in [root/'roadmap.html',out/'proofboard.html']:
 h=Links();h.feed(p.read_text());counts[str(p.relative_to(root))]=len(h.links)
 for link in h.links:
  if not link.startswith(('http:','https:','#')):assert (p.parent/link.split('#')[0]).exists(),link
s=(root/'docs/ROADMAP.md').read_text();assert s.count('- [x]')==11 and s.count('- [ ]')==98
p=root/'docs/ROADMAP-REVIEW.json';d=json.loads(p.read_text());d['checks']['scoped_checked_items']=11;d['checks']['remaining_items']=98;d['checks']['seam_checkpoint']={'static_links':counts,'roadmap_width':660,'roadmap_document_width':660,'checklist_items':109,'report_width':1280,'report_rows':5,'review':'Implementer DOM and screenshot inspection; no independent acceptance'}
for name in d['sha256']:d['sha256'][name]=hashlib.sha256((root/name).read_bytes()).hexdigest()
p.write_text(json.dumps(d,indent=2)+'\n')
paths=set()
for pattern in ['core/**/*.cpp','core/**/*.hpp','tests/scale*','unreal/PlanetCompilerHost/Source/PlanetCompilerHost/**/*','scripts/*scale*','evidence/phase-6/seams/**/*']:
 paths.update(p for p in root.glob(pattern) if p.is_file() and p!=out/'manifest.json' and '__pycache__' not in p.parts)
for name in ['CMakeLists.txt','docs/INTENT-PHASE6-SEAMS.md','docs/ROADMAP.md','docs/ROADMAP-REVIEW.json','roadmap.html','scripts/build-roadmap.py','build/core-release/libplanet_core.a']:paths.add(root/name)
paths.update((root/'unreal/PlanetCompilerHost/Binaries/Mac').glob('*PlanetCompilerHost*.dylib'))
(out/'manifest.json').write_text(json.dumps({'status':'pass','scope':'Uploaded seam checkpoint; later modifications do not rewrite historical evidence','sha256':{str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}},indent=2)+'\n')
print('Verified links, 109 checklist items, and wrote',len(paths),'checkpoint hashes.')
