# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the offline Mac check with mock browser pads and rendered stereo PCM."""
from pathlib import Path
import os
import sys
from playwright.sync_api import sync_playwright, expect

path = Path(__file__).resolve().parents[2] / "server/check-mac.html"
setup = r"""
window.mockSlots = [];
window.makePad = (index,mapping="standard",buttons=17,axes=4)=>({
  index, connected:true, mapping, id:"not-for-display",
  buttons:Array.from({length:buttons},()=>({pressed:false,value:0})),
  axes:Array(axes).fill(0)
});
Object.defineProperty(navigator,'getGamepads',{configurable:true,get(){return window.readPads}});
window.readPads=()=>window.mockSlots;
window.audioCreated=0;
window.AudioContext=class {
  constructor(){
    window.audioCreated++;
    const render=new OfflineAudioContext(2, 96000, 48000);
    window.render=render;
    this.destination=render.destination;
    this.currentTime=0;
    this.createOscillator=()=>render.createOscillator();
    this.createGain=()=>render.createGain();
    this.createChannelMerger=n=>render.createChannelMerger(n);
  }
  resume(){return Promise.resolve()}
  close(){return Promise.resolve()}
};
"""
render_audio = r"""async()=>{
  const buffer=await window.render.startRendering();
  const stats=[];
  for(let i=0;i<2;i++){
    const a=buffer.getChannelData(i);
    let peak=0,start=-1,stop=0,crossings=0;
    for(let n=1;n<a.length;n++){
      const value=Math.abs(a[n]);
      if(value>peak)peak=value;
      if(value>.0001){
        if(start===-1)start=n;
        stop=n;
      }
      if(a[n-1]<=0&&a[n]>0)crossings++;
    }
    stats.push([peak,start/buffer.sampleRate,stop/buffer.sampleRate,crossings]);
  }
  return stats;
}"""
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM"))
    p = browser.new_page(viewport={"width":1280,"height":720}, offline=True)
    errors = []
    p.on("pageerror", lambda e: errors.append(str(e)))
    p.on("request", lambda r: errors.append(r.url) if r.url != path.as_uri() else None)
    p.add_init_script(setup)
    p.goto(path.as_uri())
    state = p.locator("#state")
    expect(state).to_contain_text("Press a GamePad")
    assert p.evaluate("window.audioCreated") == 0
    p.evaluate("mockSlots=[null,makePad(1)]")
    expect(state).to_have_text("Standard · 0 held · Axes centered")
    expect(p.locator("#buttons .pad")).to_have_count(17)
    assert "not-for-display" not in p.inner_text("body")
    p.evaluate("mockSlots[1].buttons[0].pressed=true;mockSlots[1].buttons[6].value=.52;mockSlots[1].axes[2]=-.75")
    expect(state).to_have_text("Standard · 2 held · Axes active")
    expect(p.locator("#buttons .held")).to_have_count(2)
    expect(p.locator("#axes output").nth(2)).to_have_text("-0.75")
    assert p.locator("#axes b").nth(2).evaluate("e=>e.style.left") == "12.5%"
    p.evaluate("mockSlots[1].buttons[0].pressed=false;mockSlots[1].axes[2]=.04")
    expect(state).to_have_text("Standard · 1 held · Axes centered")
    expect(p.locator("#buttons .released")).to_have_text("✓ South")
    for w,h in [(1920,1080),(1280,720),(854,480),(390,844)]:
        p.set_viewport_size({"width":w,"height":h})
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"), w
        if w>=854:
            assert p.evaluate("document.querySelector('#axes').getBoundingClientRect().bottom<=innerHeight"), w
        if len(sys.argv)>1:
            p.screenshot(path=str(Path(sys.argv[1])/f"check-mac-{w}.png"))
    p.locator("#reset").click()
    expect(p.locator("#buttons .released")).to_have_count(0)
    expect(p.locator("#buttons .held")).to_have_count(1)
    p.evaluate("mockSlots.push(makePad(2,'',7,6))")
    expect(p.locator("#choose")).to_be_visible()
    p.select_option("#choose","2")
    expect(state).to_have_text("Raw · 0 held · Axes centered")
    expect(p.locator("#axes output")).to_have_count(6)
    p.evaluate("mockSlots[2].buttons[4].pressed=true")
    expect(p.locator("#buttons .held")).to_have_text("● B4")
    p.evaluate("mockSlots[2].connected=false")
    expect(state).to_have_text("Standard · 1 held · Axes centered")
    expect(p.locator("#choose")).to_be_hidden()
    p.evaluate("mockSlots=[]")
    expect(state).to_contain_text("Press a GamePad")
    expect(p.locator("#buttons .pad")).to_have_count(0)
    expect(p.locator("#axes .axis")).to_have_count(0)
    p.evaluate("mockSlots=[null,makePad(1)]")
    expect(state).to_have_text("Standard · 0 held · Axes centered")
    expect(p.locator("#buttons .released")).to_have_count(0)
    p.evaluate("readPads=()=>{throw new Error('denied')};void 0")
    expect(state).to_contain_text("access blocked")
    p.evaluate("readPads=undefined")
    expect(state).to_contain_text("unavailable")
    assert p.evaluate("audioCreated") == 0
    p.locator("#play").click()
    expect(p.locator("#play")).to_have_text("Stop")
    p.locator("#play").click()
    expect(p.locator("#sound")).to_have_text("Stopped")
    p.locator("#play").click()
    left,right=p.evaluate(render_audio)
    for i,(peak,start,stop,crossings) in enumerate((left,right)):
        assert .063 < peak < .067
        assert .08+i < start < .09+i and .72+i < stop < .74+i
        assert abs(crossings - (440,660)[i]*.65) < 2
    assert left[2]<right[1]
    expect(p.locator("#sound")).to_contain_text("Done")
    assert p.evaluate("audioCreated") == 2
    assert not errors,errors
    browser.close()
    print("Mac check passed offline · standard and raw pads, release, recenter, reconnect, API errors, rendered L/R PCM")
