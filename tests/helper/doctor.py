# SPDX-License-Identifier: GPL-3.0-or-later
"""Loopback HTTP, gamepad sequence, local-only evidence and offline rehearsal."""
from pathlib import Path
import tempfile, os, subprocess, sys
from playwright.sync_api import sync_playwright,expect
root=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as d,sync_playwright() as pw:
    d=Path(d)
    binary=d/'wizard'
    subprocess.run(['go','test','-c','-o',str(binary)],cwd=root/'helper',check=True)
    b=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM'))
    srv=subprocess.Popen([str(binary),'-test.run','TestWizardFixture'],env={**os.environ,'WARPU_FIXTURE':'active'},text=True,stdout=subprocess.PIPE)
    try:
        url=srv.stdout.readline().strip()
        assert url.startswith('http://127.0.0.1:')
        p=b.new_page(viewport=dict(width=854,height=480),locale='en')
        errors=[];sent=[]
        p.on('pageerror',lambda e:errors.append(str(e)))
        p.on('request',lambda r:sent.append(r.url))
        p.add_init_script('''
          window.pads=[];
          window.setPad=(i,pressed,x=0)=>pads[i]={id:"private controller",index:i,buttons:[{pressed}],axes:[x,0]};
          navigator.getGamepads=()=>pads;
          setPad(0,true);
          setPad(1,false);
        ''')
        p.goto(url)
        p.click('#doctor-link')
        expect(p.locator('#title')).to_have_text('WarpU Doctor')
        expect(p.locator('#checks')).to_contain_text('Off in file')
        expect(p.locator('#checks')).to_contain_text('Virtual HID Driver')
        assert not p.locator('#demo-sample').count()
        expect(p.locator('#pad')).to_contain_text('B0')
        panel=p.locator('.exercise')
        def check(v):
            expect(panel).to_have_attribute('data-phase',str(v),timeout=2400)
        def event(expr,expected):
            p.evaluate(expr)
            p.wait_for_timeout(80)
            check(expected)
        check(0)  # Existing held button must be released before starting.
        assert panel.bounding_box()['y']+panel.bounding_box()['height']<=480
        p.click('#zoom-pad')
        expect(p.locator('header')).to_be_hidden()
        p.keyboard.press('Escape')
        expect(p.locator('header')).to_be_visible()
        event('setPad(0,false)',0)
        event('setPad(0,true)',1)
        event('setPad(1,true,1)',1)
        event('setPad(0,false)',2)
        event('setPad(1,false,1)',2)
        event('setPad(0,false,-1)',2)
        event('setPad(0,false,1)',3)
        event('setPad(0,false,-1)',3)
        event('setPad(0,false)',4)
        event('setPad(0,false,-1)',5)
        event('setPad(0,false)',6)
        expect(p.locator('#pad-help')).to_contain_text('One controller')
        # Stereo and motion are always assessed separately by the viewer.
        expect(p.locator('#audio-answers')).to_be_hidden()
        p.locator('#video-answers button').first.click()
        p.click('#play-stereo')
        expect(p.locator('#audio-answers')).to_be_visible()
        p.locator('#audio-answers button').last.click()
        expect(p.locator('#page')).to_contain_text('default Windows output')
        with p.expect_download() as save:p.click('#save-report')
        report=save.value.path().read_text()
        assert 'Browser received the sequence' in report and 'Confirmed' in report and 'Issue' in report
        assert 'private controller' not in report and 'demo' not in report and 'B0' not in report
        assert not any(ip in report for ip in p.evaluate('state.ips'))
        p.click('#retry-pad')
        p.wait_for_timeout(120)
        check(0)
        event('setPad(0,true)',1)
        event('pads[0]=null', 'lost')
        p.click('#retry-pad')
        p.wait_for_timeout(120)
        event('setPad(1,true)',1)
        event("window.dispatchEvent(new Event('blur'))",'blur')
        p.click('#retry-pad')
        p.wait_for_timeout(120)
        event("() => {navigator.getGamepads=()=>{throw Error('blocked')}}",'api')
        assert p.evaluate('''() => {
            const s=padSequence();s.poll([],0);s.poll([pads[1]],50);
            s.poll([pads[1]],45050);return s.error;
        }''')=='timeout'
        p.click('#lang')
        expect(p.locator('#prompt')).to_have_text('Нет доступа к контроллерам')
        p.click('#quit')
        expect(p.locator('.layout')).to_be_hidden()
        assert srv.wait(timeout=5)==0
        assert all(u.startswith(url.split('#')[0]) for u in sent),sent
        assert not errors,errors
        p.close()
    finally:
        if srv.poll() is None:srv.terminate();srv.wait()
    demo=d/'preview.html'
    subprocess.run([sys.executable,str(root/'tools/preview_setup.py'),str(demo)],check=True)
    p=b.new_page(viewport=dict(width=390,height=844),locale='ru')
    sent.clear()
    p.on('pageerror',lambda e:errors.append(str(e)))
    p.on('request',lambda r:sent.append(r.url))
    p.goto(demo.as_uri())
    p.click('#doctor-link');p.click('#demo-sample')
    expect(p.locator('.exercise')).to_have_attribute('data-phase','6',timeout=8000)
    assert p.evaluate('document.documentElement.scrollWidth <= innerWidth')
    with p.expect_download() as save:p.click('#save-report')
    report=save.value.path().read_text()
    assert 'DEMO' in report and '192.168' not in report and 'Нет ответа' in report
    assert sent==[demo.as_uri()] and not errors,(sent,errors)
    b.close()
print('Doctor passed. Focus, held buttons, mixed pads, disconnect, timeout, stereo, private report and RU offline demo.')
