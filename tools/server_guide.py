#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a self-contained HTML edition from the reviewed guides and templates."""
import base64
import html
import re
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
server = root / 'server'
chapters = [
    ('README.md','start','Start here'), ('windows.md','win','Windows'),
    ('macos.md','mac','Mac'), ('switch.md','switch','Switch'),
    ('verification.md','measure','Measure')
]
targets = {name: key for name,key,_ in chapters}
targets.update({'../docs/hardware.md':'measure','../docs/analysis.md':'measure',
                '../docs/relay.md':'switch','../docs/computers.md':'discovery',
                '../docs/telemetry.md':'telemetry','../src/wiiu/dsu_pad.c':'mapping',
                '../tests/dsu_pad/README.md':'sensors','../docs/wake.md':'wake',
                'wake.md':'wake','mdns.md':'dns','bonjour-adapter.md':'adapter',
                'bonjour-kit.md':'kit','computers.md':'discovery',
                'hardware.md':'measure','analysis.md':'measure'})
samples = sorted([*server.glob('profiles/*.conf'), *server.glob('client/*.conf'),
                  *server.glob('apps/*.json')])
for sample in samples:
    targets[sample.relative_to(server).as_posix()] = sample.stem

def chapter(path):
    body = subprocess.check_output(['pandoc','-f','gfm','-t','html5','--no-highlight',
                                   '--wrap=none',str(path)],text=True)
    def anchor(m):
        key = m.group(1)
        if key.startswith('https://'): return m.group(0)
        if key not in targets:
            raise ValueError(f'Unresolved link {key!r} in {path.name}')
        return 'href="#'+targets[key]+'"'
    body = re.sub('href="([^"]+)"',anchor,body)
    body = re.sub(r' id="[^"]+"','',body)
    body = re.sub(r'<table[^>]*>','<div class="scroll"><table>',body).replace('</table>','</table></div>')
    return re.sub('<colgroup>.*?</colgroup>','',body,flags=re.S)

def asset(path):
    return 'data:image/png;base64,'+base64.b64encode((root/path).read_bytes()).decode()

def sample_card(path):
    tag = path.stem
    code = html.escape(path.read_text())
    where = {'client':'Wii U','profiles':'Sunshine','apps':'Sunshine application template'}[path.parent.name]
    return (f'<article id="{tag}"><div class="bar"><h3>{where} · {path.name}</h3>'
            f'<button type="button" class="save" data-name="{path.name}">Save file</button></div>'
            f'<pre><code>{code}</code></pre></article>')

def main():
    if len(sys.argv)!=2: raise SystemExit('Pass the destination HTML filename.')
    template = (server/'guide.template.html').read_text()
    nav = ''.join(f'<a href="#{key}">{name}</a>' for _,key,name in chapters)
    parts = []
    for i,(path,key,_) in enumerate(chapters,1):
        content = chapter(server/path)
        parts.append(f'<section id="{key}"><span class="num">0{i}</span>{content}</section>')
    extra = []
    for key,path in [('discovery','docs/computers.md'),('wake','docs/wake.md'),
                     ('telemetry','docs/telemetry.md'),('dns','docs/mdns.md'),
                     ('adapter','docs/bonjour-adapter.md'),('kit','docs/bonjour-kit.md'),
                     ('sensors','tests/dsu_pad/README.md')]:
        extra.append(f'<section id="{key}">{chapter(root/path)}</section>')
    code = html.escape((root/'src/wiiu/dsu_pad.c').read_text())
    extra.append('<section id="mapping"><h1>WarpU DSU mapping</h1><pre>'+code+'</pre></section>')
    for tag,value in [('NAV',nav),('CHAPTERS',''.join(parts)),('EXTRA',''.join(extra)),
                      ('FILES',''.join(map(sample_card,samples))),('ICON',asset('res/iconTex.png')),
                      ('SCREEN',asset('docs/computers.png'))]:
        template = template.replace('{{'+tag+'}}',value)
    Path(sys.argv[1]).write_text(template,encoding='utf-8')
if __name__ == '__main__':
    main()
