#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the standalone local file and exercise bounded hostile input offline."""
import json
import os
from pathlib import Path
import sys
import subprocess
from tempfile import TemporaryDirectory
from playwright.sync_api import sync_playwright

path=Path(sys.argv[1] if len(sys.argv)>1 else 'server/live.html').resolve()
errors=[]
mock_data=None
driver=Path("tools/warpu_qa.py")
if driver.is_file():
    with TemporaryDirectory() as work:
        log=Path(work)/'sample.jsonl'
        subprocess.run([sys.executable,str(driver),"--mock","--log",str(log)],
                       timeout=20,check=True,stdout=subprocess.DEVNULL)
        mock_data=log.read_text(encoding="utf-8")
def row(**kw):
    snap=dict(v=1,ms=0,screen='home',control=0,paired=1,warnings=0,focus=-1,key='',value=0,
              blocked=-1,note=0,target_fps=60,kbps=3500,trial_s=0,window=0,fps=0,decode_us=0,
              p95_us=0,draw_us=0,queue_us=0,audio_ms=0,drops=0,errors=0,loss=0)
    snap.update(kw)
    return json.dumps(dict(action='status',accepted=True,snapshot=snap))

def test(width,height,lang):
    p=browser.new_page(viewport=dict(width=width,height=height),locale=lang,offline=True)
    p.on('pageerror',lambda e: errors.append(str(e)))
    p.on('request',lambda r: errors.append(r.url) if r.url.startswith(('http:','https:')) else None)
    p.goto(path.as_uri())
    def el(name): return p.locator('#'+name)
    def click(name):el(name).click()
    def txt(name):return el(name).inner_text()
    def load(data):
        el("file").set_input_files(dict(name="sensitive.jsonl",mimeType="application/jsonl",buffer=data.encode()))
        p.wait_for_function("() => !document.body.hasAttribute('aria-busy')")
    def fit(): assert p.evaluate("document.documentElement.scrollWidth <= innerWidth")
    assert p.locator("html").get_attribute("lang")==lang
    if lang=='ru': click("lang")
    click("demo")
    fit()
    assert int(txt('count'))>=6
    click('conflict');assert 'remote' in txt('details') and 'Steam' in txt('details')
    secret='private-name<img src=x onerror=alert(1)>'
    data='\n'.join([row(),row(ms=100,screen="lab",key='latest_frame',focus=0,blocked=1,note=2,value=1),
                    row(ms=300,screen='stream',window=1,fps=57,audio_ms=32,p95_us=4400),
                    row(ms=500,screen='stream',window=1,fps=57,audio_ms=32,p95_us=4400),
                    row(ms=1500,screen='stream',window=2,fps=60,audio_ms=15),
                    row(ms=1800,screen='lab',key=secret),
                    json.dumps({'error':secret}),row(v=3),'not JSON'])
    load(data)
    assert txt('count')=='7' and txt('windows')=='2',txt('status')
    click('next');assert 'latest_frame' in txt('details')
    click('next');assert '57' in txt('details') and '32' in txt('details')
    p.keyboard.press("ArrowRight");assert txt('position').startswith('4 ')
    assert '0:00.500' in txt("details")
    p.locator("canvas").first.click(position={"x":5,"y":12})
    assert txt("position").startswith('3 ')
    p.keyboard.press('End');assert 'request' in txt('details').lower()
    click('prev')
    assert all(v not in p.locator('body').inner_text() for v in ['private-name','sensitive.jsonl'])
    assert not p.locator('img').count()
    fit()
    click('lang');assert 'событ' in p.locator('body').inner_text().lower()
    fit()
    click('lang')
    load(row(v=2)); assert el('viewer').is_hidden() and 'valid' in txt('status')
    load('{}\n'*8193);assert el('viewer').is_hidden() and 'MiB' in txt('status')
    load('x'*2097153);assert el('viewer').is_hidden() and 'MiB' in txt('status')
    load('\n'.join([row(screen="stream",window=1),row(),row(screen="stream",window=1)]))
    assert txt('windows')=='2'
    assert el("results").is_hidden()
    sample=json.loads(row(run=1,last_ms=60000,frames=3555,qa=1,owned=0,sd=1,link=0,
                          p95_gap_us=17350,gap50=2,lost=1,trims=1,simulated=True))
    sample["snapshot"]["pass"]=0
    sample.update(action="results",profile=secret,cycle=3)
    updated=json.loads(json.dumps(sample))
    updated["snapshot"]["frames"]=3556
    load(json.dumps(sample)+"\n"+json.dumps(updated))
    assert "Simulated" in txt("status") and "Simulated" in txt("runBar")
    assert "1 / 1" in txt("runCount") and "3556" in txt("runStats") and "17.35" in txt("runStats")
    assert "Did not pass" in txt("runBar") and "private-name" not in txt("results")
    del sample["snapshot"]["simulated"]
    sample["mock"]=True
    load(json.dumps(sample)+"\n"+row(ms=100))
    assert 'includes simulated' in txt("status") and "Simulated" in txt("runBar")
    assert 'QA approved' in txt('details') and 'OK' in txt('details')
    if mock_data:
        load(mock_data)
        assert txt("count")==str(len(mock_data.splitlines())),txt("status")
        assert "Simulated" in txt("status") and int(txt("windows"))>=180
        assert "3 / 3" in txt("runCount") and "quality" in txt("runBar")
        click("older");assert "response" in txt("runBar")
        click("goRun");assert "results" in txt("details")
        click("older");assert "smooth" in txt("runBar")
        assert "Passed" in txt("runBar") and "60000" in txt("runStats")
        click("lang");assert "Симуляция" in txt("results")
        fit()
    click('clear');assert el('viewer').is_hidden()
    p.close()
    print('PASS',width,height,lang)

with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM'))
    for viewport in [(1280,920,'en'),(375,812,'ru')]:test(*viewport)
    browser.close()
assert not errors,errors
print('Viewer ran locally with networking disabled. No external requests.')
