# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline Playwright tests for the standalone host motion chart."""
from pathlib import Path
import os
import sys
from playwright.sync_api import sync_playwright

url = (Path(__file__).resolve().parents[2] / "server/motion.html").as_uri()
clock = r"""
window.now = 0;
window.ticks = [];
window.buttons = [];
window.hiddenPage = false;
Object.defineProperty(performance,'now',{value:()=>window.now});
Object.defineProperty(document,'hidden',{get:()=>window.hiddenPage});
Object.defineProperty(navigator,'getGamepads',{value:()=>window.buttons});
window.requestAnimationFrame = fn => window.ticks.push(fn);
window.step = t => {
  window.now = t;
  const entries = window.ticks.splice(0);
  for (const fn of entries) fn(t);
};
window.stepSeries = (start,count,hz) => {
  for (let i=0;i<count;i++) window.step(start+i*1000/hz);
};
window.contexts = 0;
window.AudioContext = class {
  constructor() {
    window.contexts++;
    this.origin=window.now;
    const c=window.soundBuffer=new OfflineAudioContext(2,96000,48000);
    this.destination=c.destination;
    this.createGain=()=>c.createGain();
    this.createChannelMerger=n=>c.createChannelMerger(n);
    this.createOscillator=()=>c.createOscillator();
    this.state='running';
  }
  get currentTime(){return (window.now-this.origin)/1000}
  resume(){return Promise.resolve()}
  close(){this.state='closed';return Promise.resolve()}
};
"""
render_audio = r"""async()=>{
  const pcm=await window.soundBuffer.startRendering();
  let levels=[];
  for(let i=0;i<2;++i){
    const a=pcm.getChannelData(i);
    let time=-1,peak=0,stop=-1;
    for(let n=0;n<a.length;n++){
      if(Math.abs(a[n])>.001){
        if(time<0)time=n/48000;
        stop=n/48000;
      }
      peak=Math.max(peak,Math.abs(a[n]));
    }
    levels.push([time,stop,peak]);
  }
  return levels;
}"""
layout = r"""()=>{
  const board=document.querySelector('#display').getBoundingClientRect();
  const selectors=['.corner','button','.metric','#steps span','.pulse','.note span'];
  const elements=Array.from(document.querySelectorAll(selectors.join(',')));
  const errors=[];
  if(board.left < -0.5 || board.top < -0.5 || board.right>innerWidth+.5 ||
     board.bottom>innerHeight+.5)errors.push('chart outside viewport');
  elements.forEach((element,i)=>{
    const a=element.getBoundingClientRect();
    if(element.clientWidth+1<element.scrollWidth || element.clientHeight+1<element.scrollHeight)
      errors.push('clipped '+element.textContent);
    for(const other of elements.slice(i+1)){
      const b=other.getBoundingClientRect();
      if(Math.min(a.right,b.right)-Math.max(a.left,b.left)>.5 &&
         Math.min(a.bottom,b.bottom)-Math.max(a.top,b.top)>.5)
        errors.push('overlap '+element.textContent+' / '+other.textContent);
    }
  });
  return errors;
}"""


def chart(browser):
    p=browser.new_page(viewport={"width":854,"height":480},offline=True)
    errors=[]
    p.on("pageerror",lambda e: errors.append(str(e)))
    p.on("request",lambda req: errors.append(req.url) if req.url!=url else None)
    p.add_init_script(clock)
    p.goto(url)
    p.evaluate("step(0)")
    return p,errors


with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=os.environ.get("CHROMIUM"))
    p,errors=chart(browser)
    assert p.locator('.corner').all_text_contents()==['1','2','3','4']
    assert p.locator('#steps span').all_text_contents()==list(map(str,[0,8,16,24,32,64,96,128,160,192,224,235,244,255]))
    assert p.evaluate("window.contexts")==0
    p.evaluate("stepSeries(1000/60,60,60)")
    assert p.inner_text("#frame")=="000060"
    assert p.inner_text("#hz")=="60.0" and p.inner_text("#fps")=="60.0"
    assert p.inner_text("#gaps")=="0"
    for width,height in [(854,480),(1280,720),(390,844),(1920,1080)]:
        p.set_viewport_size({"width":width,"height":height})
        p.evaluate("window.dispatchEvent(new Event('resize'))")
        problems=p.evaluate(layout)
        assert not problems, problems
        if len(sys.argv)>1:
            p.screenshot(path=str(Path(sys.argv[1])/f"motion-{width}.png"))
    p.keyboard.press("2")
    p.evaluate("step(2000);step(3001)")
    assert p.inner_text("#frame")=="000060" and p.inner_text("#gaps")=="59"
    p.keyboard.press("3")
    p.evaluate("stepSeries(4000,61,60)")
    assert p.inner_text("#frame")=="000030"
    assert p.inner_text("#hz")=="60.0" and p.inner_text("#fps")=="30.0"
    p.keyboard.press("1")
    p.keyboard.press("r")
    p.evaluate("step(5000);step(19999)")
    assert p.text_content("#phase")=="Warm-up" and p.inner_text("#timer")=="00:01"
    assert p.locator('[data-rate="30"]').is_disabled()
    p.keyboard.press("3")
    assert p.get_attribute('[data-rate="60"]','aria-pressed')=='true'
    p.evaluate("stepSeries(20000,60,60)")
    assert p.text_content("#phase")=="Sample"
    # Deliberately skip precisely three source slots in a sixty-second run.
    p.evaluate("stepSeries(21050,3537,60);step(80000)")
    assert p.text_content("#phase")=="Result"
    assert p.inner_text("#gaps")=="3"
    assert "66.7 ms" in p.inner_text("#status")
    assert p.evaluate(layout)==[]
    frame_before=p.inner_text("#frame")
    p.evaluate("step(81000)")
    assert p.inner_text("#frame")!=frame_before and p.inner_text("#gaps")=="3"
    p.keyboard.press("r")
    p.evaluate("step(81500)")
    p.keyboard.press("r")
    p.evaluate("step(82000)")
    assert p.text_content("#phase")=="Continuous"
    assert p.evaluate("window.contexts")==0
    assert not errors,errors
    p.close()

    p,errors=chart(browser)
    p.keyboard.press("Space")
    assert p.inner_text("#inputValue")=="Space" and p.locator("#input.lit").count()==1
    p.evaluate("step(200)")
    assert p.locator("#input.lit").count()==0
    p.evaluate("window.buttons=[{index:1,connected:true,buttons:[{pressed:true}]}];step(300)")
    assert p.inner_text("#inputValue")=="B0" and p.locator("#input.lit").count()==1
    p.evaluate("step(500)")
    assert p.locator("#input.lit").count()==0  # Held buttons cannot retrigger.
    p.evaluate("window.buttons=[];step(600);window.buttons=[{index:1,connected:true,buttons:[{pressed:true}]}];step(700)")
    assert p.locator("#input.lit").count()==1
    p.keyboard.press("m")
    p.evaluate("step(700)")
    assert p.inner_text("#channel")=="Left" and p.locator("#sound.lit").count()==1
    p.evaluate("step(900)")
    assert p.locator("#sound.lit").count()==0
    p.evaluate("step(1700)")
    assert p.inner_text("#channel")=="Right" and p.locator("#sound.lit").count()==1
    pcm=p.evaluate(render_audio)
    for channel,(start,end,peak) in enumerate(pcm):
        assert channel<=start<channel+.002 and .03<end-start<.05 and .04<peak<.06,pcm
    p.keyboard.press("m")
    p.evaluate("step(2700)")
    assert p.inner_text("#channel")=="Off"
    p.keyboard.press("m")
    p.keyboard.press("r")
    p.evaluate("step(2800);window.hiddenPage=true;document.dispatchEvent(new Event('visibilitychange'))")
    assert p.inner_text("#channel")=="Off"
    assert "hidden" in p.inner_text("#status") and p.locator('[data-rate="30"]').is_enabled()
    assert not errors,errors
    p.close()
    browser.close()
    print("Motion chart passed offline · layouts, clock gaps, warm-up, sample bounds, input edges, visibility and stereo sync")
