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
    browser = pw.chromium.launch(executable_path=os.environ.get('CHROMIUM'))
    for width,switch in [(390,False),(1280,False),(390,True),(1280,True)]:
        path=Path(d)/('switch.html' if switch else 'guide.html')
        cmd=[sys.executable,str(root/'tools/server_guide.py'),str(path)]
        if switch: cmd.append('--switch')
        subprocess.run(cmd,check=True)
        errors=[]
        def open_guide():
            page=browser.new_page(viewport={'width':width,'height':845},offline=True)
            page.on('pageerror',lambda e: errors.append(str(e)))
            page.on('request',lambda r: errors.append(r.url) if r.url.startswith(('http:','https:')) else None)
            page.goto(path.as_uri())
            return page
        p=open_guide()
        assert not errors,errors
        assert p.evaluate('document.documentElement.scrollWidth <= innerWidth')
        assert p.evaluate('document.querySelector("nav .wrap").scrollWidth <= innerWidth')
        assert p.evaluate("""Array.from(document.links).every(a=>a.href.startsWith('https://') ||
          (a.download && a.href.startsWith('data:application/octet-stream;base64,')) ||
          (a.hash && document.getElementById(a.hash.slice(1))))""")
        if len(sys.argv)>1:
            p.screenshot(path=str(Path(sys.argv[1])/f'{path.stem}-{width}.png'))
        assert p.locator('figure').count()==(3 if switch else 4)
        assert p.evaluate('Array.from(document.images).every(i=>i.complete && i.naturalWidth>0)')
        assert p.locator('main section').first.get_attribute('id')==('switch' if switch else 'start')
        assert p.locator('#trial').count()==1
        assert p.locator('#trial a[download]').evaluate_all('a => a.map(x => x.download).sort()')==['compare.html','motion.html']
        if not switch:
            assert p.locator('#start a[href="#trial"]').count()==1
        p.get_by_role('link',name='Measure',exact=True).click()
        p.locator('#measure a[href="#trial"]').click()
        assert p.url.endswith('#trial')
        assert p.evaluate('document.querySelector("#trial").scrollWidth <= innerWidth')
        expected={'lichii_apps.py','motion.html','compare.html'}
        if not switch:
            expected.add('check-mac.html')
        assert p.locator('a[download]').count()==len(expected)
        for link in p.locator('a[download]').all():
            with p.expect_download(timeout=4000) as pending:
                link.click()
            item=pending.value
            assert item.suggested_filename in expected
            expected.remove(item.suggested_filename)
            folder='tools' if item.suggested_filename.endswith('.py') else 'server'
            assert item.path().read_bytes()==(root/folder/item.suggested_filename).read_bytes()
        assert not expected
        # Test profile selection from a fresh page. The full guide has
        # eleven downloads across the two independent user journeys.
        p.close()
        p=open_guide()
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
            if switch and sample.name=='macos.conf': continue
            with p.expect_download(timeout=4000) as pending:
                p.locator('#'+sample.stem+' button').click()
            file = pending.value
            assert file.suggested_filename==sample.name
            assert file.path().read_text()==sample.read_text().replace('192.168.1.40','172.31.6.1')
        assert not errors,errors
        p.close()
    browser.close()
    print('Both offline guides, layouts, links, LAN validation, tools and profile downloads passed')
