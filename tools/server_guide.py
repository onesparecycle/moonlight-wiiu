#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a self-contained HTML edition from the reviewed guides and templates."""
import argparse
import base64
import html
import re
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1]
server = root / 'server'
chapters = [
    ('README.md','start','Start here'), ('windows.md','win','Windows'),
    ('macos.md','mac','Mac'), ('switch.md','switch','Switch'),
    ('verification.md','measure','Measure')
]
library = ('lichii-apps.md','library','Library')
trial = ('trial.md','trial','Trial')
targets = {name: key for name,key,_ in [*chapters,library,trial]}
attachments = {name:server/name for name in ('check-mac.html','motion.html','compare.html')}
attachments['../tools/lichii_apps.py'] = root/'tools/lichii_apps.py'
targets.update({'../server/trial.md':'trial','../docs/hardware.md':'measure','../docs/analysis.md':'measure',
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
        if key in attachments:
            download = attachments[key]
            data = base64.b64encode(download.read_bytes()).decode()
            return f'download="{download.name}" href="data:application/octet-stream;base64,{data}"'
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
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('destination',type=Path)
    parser.add_argument('--switch',action='store_true',help='Focused Lichii and Switch walkthrough')
    args = parser.parse_args()
    switch = args.switch
    navigation = [chapters[3],library,chapters[1],chapters[4]] if switch else chapters
    sequence = [*navigation,trial] if switch else [*chapters[:4],library,chapters[4],trial]
    files = [p for p in samples if not switch or p.stem!='macos']
    template = (server/'guide.template.html').read_text()
    nav = ''.join(f'<a href="#{key}">{name}</a>' for _,key,name in navigation)
    parts = []
    for i,(path,key,_) in enumerate(sequence,1):
        content = chapter(server/path)
        def figure(png,caption):
            return (f'<figure><img src="{asset("docs/"+png+".png")}" width="740" alt="{caption}">'
                    f'<figcaption>{caption} · Host-rendered preview with sample data</figcaption></figure>')
        if key=='trial':
            content = content.replace('<h2>Read the result</h2>',
                                      '<h2>Read the result</h2>'+figure('trial-report','Left opens the last trial on Home'))
        if key=='switch':
            content = content.replace('<h3>More games and covers</h3>',
                                      figure('switch-setup','Y shows the controller destination')+
                                      '<h3>More games and covers</h3>')
            if not switch:
                content = content.replace('<h2>Quick checklist',figure('switch','Right opens Switch games')+
                                          '<h2>Quick checklist')
            content = content.replace('<h2>5. Verify the return path</h2>',
                                      '<h2>5. Verify the return path</h2>'+figure('switch-quick','Live DSU subscription'))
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
                      ('FILES',''.join(map(sample_card,files))),('ICON',asset('res/iconTex.png')),
                      ('TITLE','Switch games with Lichii' if switch else 'Host setup guide'),
                      ('BADGE','SWITCH GUIDE' if switch else 'HOST GUIDE'),
                      ('HEADLINE','Your Switch games<br>on the GamePad.' if switch else 'Get a game onto<br>your GamePad.'),
                      ('LEAD','Set up Lichii on Windows, add games to Sunshine and check touch and sticks on Wii U.' if switch
                              else 'Stream a Windows PC or Mac to Wii U. Check stereo sound and game controls, then measure wired 480p60.'),
                      ('NUMBER',f'{len(sequence)+1:02d}'),('FIRST',sequence[0][1]),
                      ('ALT','WarpU Switch library with example titles' if switch else 'WarpU computer picker with example hosts'),
                      ('SCREEN',asset('docs/switch.png' if switch else 'docs/computers.png'))]:
        template = template.replace('{{'+tag+'}}',value)
    args.destination.write_text(template,encoding='utf-8')
if __name__ == '__main__':
    main()
