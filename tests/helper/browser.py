# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the real local UI and HTTP handlers with a simulated host and no installer."""
from pathlib import Path
import tempfile, os, subprocess
from playwright.sync_api import sync_playwright,expect
root=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as d,sync_playwright() as pw:
    binary=Path(d)/'wizard'
    subprocess.run(['go','test','-c','-o',str(binary)],cwd=root/'helper',check=True)
    b=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM'))
    for platform,width,lang in [('mac',1200,'ru'),('windows',1280,'en'),('active',390,'ru'),('legacy',375,'en'),('unsupported',375,'ru')]:
        srv=subprocess.Popen([str(binary),'-test.run','TestWizardFixture'],env={**os.environ,'WARPU_FIXTURE':platform},text=True,stdout=subprocess.PIPE)
        try:
            url=srv.stdout.readline().strip()
            assert url.startswith('http://127.0.0.1:'),url
            p=b.new_page(viewport=dict(width=width,height=850),locale=lang)
            errors=[];sent=[]
            p.on('pageerror',lambda e:errors.append(str(e)))
            p.on('request',lambda r:sent.append(r.url))
            p.add_init_script('navigator.getGamepads=()=>[{buttons:[{pressed:true}],axes:[0,0.2],index:0}]')
            p.goto(url)
            expect(p.locator('nav button')).to_have_count(5)
            assert '#' not in p.url and p.locator('html').get_attribute('lang')==lang
            def nav(n):
                p.locator('nav button').nth(n).click()
                expect(p.locator('nav button').nth(n)).to_have_attribute('aria-current','step')
                assert p.evaluate('document.documentElement.scrollWidth <= innerWidth'),(platform,n)
            def action(a):
                p.locator('[data-action='+a+']').click()
                expect(p.locator('dialog')).to_be_visible()
                p.click('#allow')
                expect(p.locator('#status')).to_contain_text('Fixture')
            if platform in ('active','unsupported'):
                assert not p.locator('[data-action=install]').count()
            else:
                p.click('[data-action=install]');p.click('#cancel')
                assert p.locator('[data-action=install]').count()
                action('install')
                expect(p.locator('[data-action=install]')).to_have_count(0)
            nav(1)
            if platform in ('windows','mac'):action('driver' if platform=='windows' else 'broker')
            if platform=='legacy':assert not p.locator('[data-action=driver]').count()
            nav(2)
            if platform!='mac':p.select_option('#profile','windows-amd')
            expect(p.locator('pre')).to_contain_text('videotoolbox' if platform=='mac' else 'amdvce')
            if platform in ('active','unsupported'):assert not p.locator('[data-action=apply]').count()
            else:action('apply')
            nav(3)
            if platform=='active':expect(p.locator('a[href="https://localhost:47990"]')).to_be_visible()
            nav(4);expect(p.locator('#pad')).to_contain_text('B0')
            p.click('#page button');p.click('#lang')
            assert p.locator('html').get_attribute('lang')!=lang
            p.click('#next')
            expect(p.locator('.layout')).to_be_hidden()
            assert not errors,errors
            assert all(u.startswith(url.split('#')[0]) for u in sent),sent
            assert srv.wait(timeout=5)==0
            p.close()
        finally:
            if srv.poll() is None:srv.terminate();srv.wait()
    b.close()
print('Setup · Mac, Windows, legacy, existing and unsupported fixtures passed in EN/RU with local-only requests')
