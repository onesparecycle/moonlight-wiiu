#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Optional browser test. Requires Playwright, Chromium and Pillow."""
from io import BytesIO
import os
from pathlib import Path
from PIL import Image
from playwright.sync_api import sync_playwright

html = Path(__file__).resolve().parents[2] / 'server/color.html'
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM') or None,
                                 args=['--disable-gpu', '--force-color-profile=srgb'])
    for width, height in [(854, 480), (1280, 720), (1920, 1080), (390, 844)]:
        page = browser.new_page(viewport=dict(width=width, height=height), locale='ru-RU', offline=True)
        errors = []
        page.on('pageerror', lambda e: errors.append(str(e)))
        page.goto(html.as_uri())
        for lang in ('ru', 'en'):
            assert page.locator('html').get_attribute('lang') == lang
            assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
            assert page.evaluate('document.documentElement.scrollHeight <= innerHeight'), (width,height,lang)
            shot = page.screenshot()
            image = Image.open(BytesIO(shot)).convert('RGB')
            patches = page.locator('.patch, #colors i').evaluate_all(
                'els => els.map(el=>{let b=el.getBoundingClientRect();return [b.x+b.width/2,b.y+b.height/2]})')
            levels = [0,4,8,12,16,20,24,32,48,64,191,207,223,227,231,235,239,243,251,255]
            colors = [(n,n,n) for n in levels] + [
                (191,191,191),(191,191,0),(0,191,191),(0,191,0),(191,0,191),(191,0,0),(0,0,191),(0,0,0)]
            assert len(patches) == len(colors)
            for (x,y), expected in zip(patches, colors):
                assert image.getpixel((int(x),int(y))) == expected
            if os.getenv('PATTERN_PREVIEW'):
                Path(os.environ['PATTERN_PREVIEW'],f'{lang}-{width}.png').write_bytes(shot)
            page.locator('#lang').click()
        page.goto(html.with_name('compare.html').as_uri())
        image = Image.open(BytesIO(page.screenshot())).convert('RGB')
        for j, rgb in enumerate(colors[:10]+[(128,128,128)]+colors[10:20]+colors[21:27]+[colors[20]]):
            x = int(width*(90+74*(j%7))/1280)
            y = int(height*(188+105*(j//7))/720)
            assert image.getpixel((x,y)) == rgb, (j,x,y)
        assert not errors, errors
        page.close()
    browser.close()
    print('PASS offline SDR chart, RU/EN, 4 layouts, 336 sampled RGB patches')
