# SPDX-License-Identifier: GPL-3.0-or-later
import os, tempfile
from pathlib import Path
from playwright.sync_api import sync_playwright
from PIL import Image

with tempfile.TemporaryDirectory() as d,sync_playwright() as pw:
    fixture=Path(d)/'pair.png'
    img=Image.new('RGB',(640,360),(80,90,100))
    img.paste((50,80,110),(320,0,640,360))
    img.save(fixture)
    b=pw.chromium.launch(executable_path=os.environ.get('CHROMIUM'))
    p=b.new_page(offline=True)
    errors=[]
    p.on('pageerror',lambda e: errors.append(str(e)))
    p.goto(Path('server/lab.html').resolve().as_uri())
    for button in ['pulse','input','pattern']:
        p.click('#'+button)
        p.wait_for_selector('#screen')
        p.click('#exit')
        p.wait_for_selector('#screen',state='hidden')
    for field,selector in [('clip','still'),('photo','sample')]:
        p.set_input_files('#'+field,fixture)
        c=p.locator('#'+selector)
        c.scroll_into_view_if_needed()
        box=c.bounding_box()
        for x in [.25,.75]:
            c.click(position={'x':x*box['width'],'y':box['height']/2})
    assert '--points' in p.inner_text('#cmd')
    assert '30,10,-10' in p.inner_text('#result')
    assert not errors,errors
    b.close()
print('PASS offline targets, coordinate helper and paired RGB sampling')
