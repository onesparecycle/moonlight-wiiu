# SPDX-License-Identifier: GPL-3.0-or-later
"""Optional offline check. Requires Python Playwright, Chromium and Pandoc."""
from pathlib import Path
import tempfile
import os
import subprocess
import sys
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as d, sync_playwright() as pw:
    path = Path(d)/'guide.html'
    subprocess.run([sys.executable, str(root/'tools/server_guide.py'),str(path)],check=True)
    browser = pw.chromium.launch(executable_path=os.environ.get('CHROMIUM'))
    for width in [390,1280]:
        p = browser.new_page(viewport={'width':width,'height':845},offline=True)
        errors=[]
        p.on('pageerror',lambda e: errors.append(str(e)))
        p.on('request',lambda r: errors.append(r.url) if r.url.startswith(('http:','https:')) else None)
        p.goto(path.as_uri())
        assert not errors,errors
        assert p.evaluate('document.documentElement.scrollWidth <= innerWidth')
        assert p.evaluate('document.querySelector("nav .wrap").scrollWidth <= innerWidth')
        assert p.evaluate("""Array.from(document.links).every(a=>a.href.startsWith('https://') ||
          (a.hash && document.getElementById(a.hash.slice(1))))""")
        if len(sys.argv)>1:
            p.screenshot(path=str(Path(sys.argv[1])/f'host-guide-{width}.png'))
        p.get_by_role('link',name='Get configs').click()
        p.fill('#pc','10.1.2.34')
        p.fill('#console','10.1.2.67')
        assert '10.1.2.67:26760' in p.inner_text('#result')
        assert p.inner_text('#warpu-switch code').count('10.1.2.34')==2
        assert "$dsu = '10.1.2.67:26760'" in p.inner_text('#switch')
        assert 'udp_input_servers=10.1.2.67:26760' in p.inner_text('#switch')
        assert '127.0.0.1:26760' in p.inner_text('#switch')
        p.fill('#pc','192.168.1.23')
        p.fill('#console','192.168.1.40')
        assert 'udp_input_servers=192.168.1.40:26760' in p.inner_text('#switch')
        assert 'address = 192.168.1.23' in p.inner_text('#warpu-switch')
        p.fill('#console','10.1.2.67')
        for ip in ['10.1.2.67','10.1.2.999','01.1.2.3','127.0.0.1','172.32.0.1','224.0.0.251','192.168.1.1:99','8.8.8.8']:
            p.fill('#pc',ip)
            assert p.is_disabled('#warpu-switch button'),ip
            assert 'udp_input_servers=<WII_U_IP>:26760' in p.inner_text('#switch')
        p.fill('#pc','172.31.6.1')
        for sample in sorted((root/'server').glob('*/*')):
            if sample.suffix not in ['.conf','.json']: continue
            with p.expect_download(timeout=4000) as pending:
                p.locator('#'+sample.stem+' button').click()
            file = pending.value
            assert file.suggested_filename==sample.name
            assert file.path().read_text()==sample.read_text().replace('192.168.1.40','172.31.6.1')
        assert not errors,errors
        p.close()
    browser.close()
    print('Offline mobile and desktop guide, links, LAN validation and all seven downloads passed')
