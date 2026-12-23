#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a mobile-friendly, installation-free walkthrough of the same Setup view."""
import base64
import json
from pathlib import Path
import sys
src=Path(__file__).resolve().parents[1]/'helper'
def read(name):return (src/name).read_text()
img='data:image/png;base64,'+base64.b64encode((src/'icon.png').read_bytes()).decode()
html=read('ui.html').replace('/icon.png',img).replace('<script defer src="/ui.js"></script>','').replace('<script defer src="/doctor.js"></script>','')
html=html.replace('<link rel="stylesheet" href="/ui.css">','<style>'+read('ui.css')+'''
#demo{background:#fff3d4;text-align:center;padding:11px 6px;color:#66451e}
#demo button{font-size:14px;padding:5px 13px;min-height:34px;margin:2px}
#demo button.chosen{color:#fff;background:#006e7e}
#demo b{margin:0 12px;display:inline-block}
</style><meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data:; connect-src 'none'">''')
html=html.replace('<body>','''<body><div id="demo"><b id="badge">DEMO · Без установки</b>
<button data-os="mac">Mac</button><button data-os="win">Windows 11</button>
<button data-os="legacy">Windows 10</button></div>''')
js=read('doctor.js')+'\n'+read('ui.js')
def replace_block(a,b,replacement):
    global js
    js=js[:js.index(a)]+replacement+js[js.index(b):]
replace_block('let key=location.hash','let ru=','')
replace_block('function link(text,url)', 'function status','function link(text,url){}\n')
replace_block('async function request(action', 'function end()', r'''
let sample;
function choose(os) {
  const mac=os==='mac',legacy=os==='legacy';
  sample={settings:{readable:false},process:'stopped',os:mac?'darwin':'windows',arch:mac?'arm64':'amd64',version:mac?'15.8':legacy?'build 19045':'build 22631',
   supported:true,legacy,sunshine:false,config:false,web:false,broker:false,driver:false,vigem:false,running:false,profile:mac?'macos':''};
  document.querySelectorAll('#demo button').forEach(b=>b.classList.toggle('chosen',b.dataset.os===os));
  selected='';step=0;run('inspect');
}
async function request(action,profile='') {
 if(action==='inspect')return {host:sample,profiles,ips:['192.168.1.25']};
 if(action==='close')return {closed:true};
 if(action==='install'){sample.sunshine=true;sample.config=true;sample.settings={readable:true,controller:"on",audio:"on"}}
 if(action==='driver')sample.driver=true;
 if(action==='broker')sample.broker=true;
 if(action==='start'){sample.web=true;sample.running=true;sample.process="running"}
 return {message:t('Simulation only. No changes were made.','Демонстрация. На устройстве ничего не изменилось.')};
}
''')
js=js.replace(" try{sessionStorage.removeItem('WarpU')}catch{}","")
js=js.replace("if(!state)return;",'''if(!state)return;
 $('#badge').textContent=t('DEMO · No downloads or installation','ДЕМО · Без загрузок и установки');''')
js=js.replace("status(download?", "status(false?")
js=js[:js.rindex("run('inspect');")]
js=js.replace(' // Demo controls are injected only into the offline preview build.',r'''
 let rehearsal=0;
 const pretend=button(controls,t('Simulate input','Демо нажатий'),()=>{
  seq=padSequence();last='';rehearsal=performance.now();update();
 });pretend.id='demo-sample';
 retry.addEventListener('click',()=>rehearsal=0);
 function inputs(ms){
  if(!rehearsal)return navigator.getGamepads();
  const i=Math.min(6,Math.floor((ms-rehearsal)/720));
  return [{index:0,buttons:[{pressed:i===1}],axes:[i===3?1:i===5?-1:0,0]}];
 }
''').replace('Array.from(navigator.getGamepads())','Array.from(inputs(ms))')
js=js.replace("if(document.hasFocus())seq.poll","if(rehearsal||document.hasFocus())seq.poll")


js=js.replace("$('#title').textContent=t('Setup closed','Мастер закрыт')","$('#title').textContent=t('Demo closed','Демонстрация завершена')")
profiles={}
for p in (src/'presets').glob('*.conf'):
    profiles[p.stem]=p.read_text().strip()+'\n'+('audio_sink =\n' if p.stem=='macos' else 'controller = enabled\ngamepad = x360\nstream_audio = enabled\n')
js+='const profiles='+json.dumps(profiles)+';\n'
js+="document.querySelectorAll('#demo button').forEach(b=>b.onclick=()=>choose(b.dataset.os));choose('mac');"
assert 'fetch(' not in js and 'sessionStorage' not in js and '</script' not in js
Path(sys.argv[1]).write_text(html.replace('</body>','<script>'+js+'</script></body>'))
