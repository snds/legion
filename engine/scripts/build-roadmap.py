#!/usr/bin/env python3
"""Build the offline roadmap from its single Markdown source; no dependencies."""
from pathlib import Path
import html,re
ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'docs/ROADMAP.md'
def inline(text):
    escaped=html.escape(text)
    def link(match):
        target=html.unescape(match[2])
        path=(SOURCE.parent/target).resolve().relative_to(ROOT)
        return f'<a href="{html.escape(str(path),quote=True)}">{match[1]}</a>'
    return re.sub(r'\[([^\]]+)\]\(([^)]+)\)',link,escaped)
def build():
    lines=SOURCE.read_text().splitlines();out=[];nav=[];in_list=False
    for line in lines:
        if not line.strip():
            if in_list:out.append('</ul>');in_list=False
            continue
        if line.startswith('# '):out.append('<h1>'+inline(line[2:])+'</h1>')
        elif line.startswith('## '):
            title=line[3:];slug=re.sub(r'[^a-z0-9]+','-',title.lower()).strip('-')
            nav.append(f'<a href="#{slug}">{html.escape(title)}</a>')
            out.append(f'<h2 id="{slug}">{inline(title)}</h2>')
        elif line.startswith('- ['):
            if not in_list:out.append('<ul class="checklist">');in_list=True
            checked=line[3]=='x';status='Tested experiment' if checked else 'Remaining'
            out.append(f'<li><span class="check" aria-label="{status}">{"✓" if checked else "□"}</span><span>{inline(line[6:])}</span></li>')
        else:
            cls='gate' if line.startswith('Exit gate:') else 'meta' if line.startswith(('Status:','Updated:')) else ''
            out.append(f'<p class="{cls}">{inline(line)}</p>')
    if in_list:out.append('</ul>')
    css='''*{box-sizing:border-box}html{scroll-padding-top:2rem}body{margin:0;background:#f5f3ec;color:#202b2b;font:17px/1.65 system-ui,sans-serif}a{color:#285650;text-underline-offset:.2em}a:hover{text-decoration-thickness:2px}a:focus-visible,button:focus-visible{outline:3px solid #285650;outline-offset:4px}.skip{position:absolute;left:-10000px}.skip:focus{left:1rem;top:1rem;background:#fff;padding:1rem;z-index:3}.layout{display:grid;grid-template-columns:17rem minmax(0,1fr);max-width:1280px;margin:auto;gap:4rem;padding:3rem 2rem}aside{position:sticky;top:2rem;align-self:start;max-height:calc(100vh - 4rem);overflow:auto;font-size:.86rem;padding-right:.5rem}aside a{display:block;padding:.48rem 0;text-decoration:none}aside a:hover{text-decoration:underline}aside .brand{font-weight:750;letter-spacing:.09em;font-size:.75rem;margin:0 0 1rem}main{max-width:72ch;min-width:0}h1{font-size:clamp(2.1rem,4vw,3.4rem);line-height:1.12;letter-spacing:-.04em;margin:.2rem 0 1.5rem;font-weight:750}h2{font-size:1.55rem;line-height:1.25;margin:3.5rem 0 1.25rem;padding-top:1.5rem;border-top:1px solid #bbbeb4;letter-spacing:-.025em}p{margin:1rem 0}.meta{font-size:.9rem;color:#505f59}.gate{font-weight:650}.checklist{padding:0;list-style:none}.checklist li{display:flex;gap:.85rem;margin:.9rem 0}.check{flex:0 0 1.2rem;color:#285650;font-size:1.15rem}.tools{display:flex;gap:1rem;align-items:center;margin-bottom:2rem;font-size:.9rem}button{font:inherit;background:transparent;color:#285650;border:1px solid #687971;padding:.55rem .9rem;border-radius:3px;cursor:pointer}footer{margin-top:4rem;font-size:.85rem;color:#505f59}@media(max-width:850px){.layout{display:block;padding:1.4rem}aside{position:static;max-height:none;margin-bottom:2rem}aside nav{max-height:11rem;overflow:auto;display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:0 1rem}aside a{font-size:.8rem}main{max-width:none}h2{margin-top:2.5rem}}@media print{body{background:white;font-size:11pt}.layout{display:block;padding:0}aside,.tools,.skip{display:none}main{max-width:none}h2{break-after:avoid}li{break-inside:avoid}a{color:inherit}footer{display:none}}'''
    page='<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Planet Compiler — Living roadmap</title><style>'+css+'</style></head><body><a class="skip" href="#content">Skip to roadmap</a><div class="layout"><aside><p class="brand">PLANET COMPILER / FIELD GUIDE</p><nav aria-label="Roadmap sections">'+''.join(nav)+'</nav></aside><main id="content"><div class="tools"><button type="button" onclick="window.print()">Print / save PDF</button><a href="docs/ROADMAP.md">Editable source</a></div>'+''.join(out)+'<footer>Living reference · Stored with the project · Works offline · Status changes are recorded in the source, not in browser storage.</footer></main></div></body></html>'
    (ROOT/'roadmap.html').write_text(page)
    return page
if __name__=='__main__':
    page=build();print('Built roadmap.html from docs/ROADMAP.md')
