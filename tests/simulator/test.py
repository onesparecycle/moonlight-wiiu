#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the actual standalone HTML in offline Chromium, without a web server."""
from base64 import b64decode
from io import BytesIO
import os
from pathlib import Path
import re
import sys
from zipfile import ZipFile
from playwright.sync_api import sync_playwright

path = Path(sys.argv[1] if len(sys.argv)>1 else 'simulator/out/WarpU-Simulator.html').resolve()
html = path.read_text(encoding="utf-8")
archive = re.search(r'data:application/zip;base64,([^"]+)', html)[1]
with ZipFile(BytesIO(b64decode(archive))) as z:
    assert z.testzip() is None
    for name in ['src/wiiu/menu.c','src/wiiu/locale_ui.h','src/wiiu/tune_view.h','src/wiiu/shelf_view.h',
                 'simulator/bridge.c','src/config.c','LICENSE','simulator/build.sh','toolchain-notices/Zig-LICENSE']:
        assert name in z.namelist(), name
    for name in z.namelist():
        assert not Path(name).is_absolute() and '..' not in Path(name).parts
        if not name.startswith("toolchain-notices/"):
            assert z.read(name)==Path(name).read_bytes(), name
    assert not any(set(n.split('/'))&{'keys','logs','.git','runtime'} for n in z.namelist())
errors=[]
with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM'))
    def check(viewport,locale):
        p=browser.new_page(viewport=viewport,locale=locale,offline=True,has_touch=True)
        p.on("pageerror",lambda e: errors.append(str(e)))
        p.on("request",lambda r: errors.append(r.url) if r.url.startswith(("http:","https:")) else None)
        p.goto(path.as_uri())
        canvas=p.locator('canvas')
        def labels():
            return canvas.get_attribute("aria-label") or ""
        def expect(text):
            assert text in labels(), (text,labels())
        def keys(seq):
            for key in seq.split():
                p.keyboard.press(key)
        def click(id):
            p.locator('#'+id).click()
        def choose(index):
            p.locator("#scenario").select_option(index=index)
        def jump(index):
            p.locator(f'[data-go="{index}"]').click()
        def tap(x,y):
            area=canvas.bounding_box()
            p.touchscreen.tap(area['x']+x*area['width']/1280,area['y']+y*area['height']/720)
        def layout():
            assert p.evaluate("document.documentElement.scrollWidth <= innerWidth")
            rect=canvas.bounding_box()
            assert rect['width']>240 and rect['height']>130
        expect("Desktop")
        layout()
        assert p.locator('#fail').is_hidden()
        if locale=='ru':
            assert "Симулятор" in p.title() or "Симулятор" in p.locator("h1").inner_text()
            expect('Программы')
            jump(7); expect("Все настройки")
            jump(11); expect("Язык меню")
            keys('ArrowRight');expect("Menu language")
            keys('b');jump(0);expect('Программы')
            click("lang")
        expect('Apps')
        tap(1065,530); expect("Help")
        p.locator('[data-key="8"]').tap(); expect("WarpU Doctor")
        keys("x"); expect("Read and write OK")
        jump(7); expect("Feature lab")
        tap(1136,227)
        tap(212,284)
        expect("Interaction"); expect("display_age_ms")
        keys("y x"); expect("Ready")
        jump(5); expect("IP Address")
        jump(1); p.wait_for_function("() => document.querySelector('canvas').ariaLabel.includes('Arcade')")
        layout()
        if viewport['width']>=1050:
            jump(0)
            keys('ArrowDown Equal'); expect("High contrast")
            keys('ArrowRight ArrowDown ArrowRight a b')
            expect('Программы')
            click("restart");expect('Программы')
            jump(11);expect('Высокий контраст')
            keys('ArrowRight ArrowDown ArrowRight a b')
            expect('Apps')
            jump(0)
            keys("x ArrowRight y b g")
            expect("Pocket Rally");expect("Unpin")
            click("restart");keys("g a")
            assert p.locator("#active").inner_text()=="Pocket Rally"
            click("combo");expect("Quick controls")
            click("lang"); expect("Меню игры"); expect("Закрыть игру")
            expect("Зажмите X для цветов RC3.9")
            click("lang"); expect("Quick controls")
            expect("Hold X for RC3.9 colors")
            p.keyboard.down('x')
            keys('b a ArrowDown')
            assert canvas.is_hidden() and "Release X" in p.locator("#context").inner_text()
            p.keyboard.up('x')
            assert canvas.is_visible()
            expect("Quick controls")
            keys('ArrowDown ArrowDown ArrowDown a')
            expect("Simulation finished")
            keys('ArrowRight');expect("Paper Planes")
            keys('b Equal ArrowRight Equal'); expect("1280 x 720")
            click("restart");expect("1280 x 720")
            click("safe");expect("Temporary settings")
            keys("a x");expect("1280 x 720")
            for n,label in [(1,"Pair required"),(2,"No IPv4"),(3,"Socket failed"),(4,"Computers"),
                            (5,"Play"),(6,"GamePad disabled"),(7,"WarpU Doctor"),(8,"55.40"),(9,"Computers")]:
                choose(n)
                expect(label)
                if n==1:
                    keys('a');expect("PIN");keys('a');expect("Ready")
                if n==3:
                    p.locator("#launcher").select_option(index=1)
                    keys("ArrowDown a"); expect("Mii Maker")
                if n==5:
                    keys('a');expect("No complete video")
                if n==7:
                    keys('x');expect("Check card")
            choose(0)
            p.locator('summary').click()
            click("read")
            assert "width = 1280" in p.locator("#editor").input_value()
            p.locator("#editor").fill("address = example.local\napp = Test App\ninvalid_key = 8\n")
            click("apply"); expect("example.local"); expect("Test App"); expect("warning")
            click("reset")
            jump(0)
            jump(4)
            keys("Equal"); expect("Calibration")
            keys("a x")
            assert p.evaluate("!!core.tuning()")
            keys("b"); expect("Test stopped")
            click("restart")
            jump(10)
            keys("a x")
            assert p.evaluate("!!core.tuning()")
            p.wait_for_function("() => !core.tuning() && core.mode()===0",timeout=12000)
            expect("Suggested")
            keys("ArrowLeft a");expect("applied in memory")
            click("restart")
            # Browser API test double, standard layout, top face button = X.
            p.evaluate("""() => {
                window.mock={connected:true,mapping:"standard",axes:[0,0],buttons:Array.from({length:16},()=>({pressed:false}))};
                Object.defineProperty(navigator,'getGamepads',{value:()=>[window.mock],configurable:true});
            }""")
            jump(0); p.evaluate("window.mock.buttons[3].pressed=true")
            p.wait_for_function("() => document.querySelector('canvas').ariaLabel.includes('Pocket Rally')",timeout=4000)
            p.evaluate("window.mock.buttons[3].pressed=false")
        assert p.locator('#fail').is_hidden()
        layout()
        print("PASS",viewport,locale)
        p.close()
    for w,h,lang in [(1280,920,'en'),(375,812,'ru'),(844,390,'ru')]:
        check(dict(width=w,height=h),lang)
    browser.close()
assert not errors,errors
print('Offline Wasm worked across three viewports without network requests')
