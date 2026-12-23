// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
// Local-only evidence. Never ask for a controller name, pair a device, stream
// raw button events, read the clipboard, or make the wizard visible on the LAN.
let closeDoctor=()=>{};
function padSequence(){
 let phase=0,locked=-1,deadline=0,error='',initial=true;
 const held=new Set();
 function lost(i){
  if(locked===i && phase!==6)error='lost';
 }
 function poll(pads,ms){
  if(error||phase===6)return;
  if(phase && ms>=deadline){error='timeout';return}
  if(phase && !pads.some(g=>g.index===locked)){error='lost';return}
  for(const g of pads){
   const pressed=g.buttons.slice(0,4).some(b=>b.pressed);
   if(initial&&pressed)held.add(g.index);
   if(!pressed)held.delete(g.index);
   if(phase && g.index!==locked)continue;
   const x=g.axes[0],y=g.axes[1];
   const center=Number.isFinite(x)&&Number.isFinite(y)&&Math.abs(x)<.25&&Math.abs(y)<.25;
   if(!phase){
    if(pressed&&!held.has(g.index)){
     locked=g.index;deadline=ms+45000;phase=1;
    }
   }else if(phase===1){
    if(!pressed&&center)phase=2;
   }else if(!pressed){
    if(phase===2&&x>.65)phase=3;
    else if(phase===3&&center)phase=4;
    else if(phase===4&&x<-.65)phase=5;
    else if(phase===5&&center)phase=6;
   }
  }
  initial=false;
 }
 return {poll,lost,
  interrupt(why){if(phase!==6)error=why},
  get phase(){return phase}, get locked(){return locked},get error(){return error}
 };
}

// No arbitrary OS values or paths in the report. Values below are curated
// labels only, including for unexpected settings or a custom installation.
function hostChecks(o,mac,hasLAN){
 const d=o.settings||{}, rows=[];
 const check=(name,found,positive,negative,help,success='ok')=>
   rows.push({name,detail:found?positive:negative,help:found?'':help,kind:found?success:'review'});
 const found=t('Detected','Обнаружен'),miss=t('Check','Проверить');
 check(t('Private IPv4','Локальный IPv4'),hasLAN,t('Available','Есть'),miss,
  t('Connect to your home router. Compare addresses in Pair. VPN adapters can also appear.',
    'Подключитесь к домашнему роутеру. Сверьте адреса в разделе «Связь». Там могут быть и адреса VPN.'));
 check('Sunshine',o.process==='running',t('Running','Запущен'),
  o.process==='stopped'?t('Stopped','Остановлен'):o.sunshine?found:t('Unknown','Неизвестно'),
  t('Start Sunshine and check again. For a portable copy open its folder.',
    'Запустите Sunshine и нажмите «Проверить». Переносную версию откройте из её папки.'));
 check('TCP 47990',o.web,t('Local reply','Есть ответ'),t('No reply','Нет ответа'),
  t('Check the local Sunshine page and its configured port. A local reply only checks the listener.',
    'Проверьте локальную страницу Sunshine и её порт. Ответ подтверждает только доступность порта.'));
 const enabled=t('On in file','Вкл. в файле'),unset=t('Unspecified','Не задано');
 const flag=v=>v==='off'?t('Off in file','Выкл. в файле'):v==='unknown'?miss:unset;
 if(!d.readable){
  rows.push({name:'sunshine.conf',detail:t('Unknown','Неизвестно'),kind:'unknown',
   help:t('Open Sunshine settings to check Input and Audio if using defaults, a custom location or a complex configuration.',
     'Проверьте Input и Audio в Sunshine. Возможно, используются настройки по умолчанию, другой каталог или сложный формат.')});
 }else{
  check(t('Controller','Геймпад'),d.controller==='on',enabled,flag(d.controller),
   t('Check Sunshine → Configuration → Input. Enable controllers and reconnect.', 'В Sunshine → Configuration → Input включите контроллеры и подключитесь заново.'));
  check(t('Stream audio','Передача звука'),d.audio==='on',enabled,flag(d.audio),
   t('Enable audio streaming in Sunshine. Reconnect after saving.','Включите передачу звука в Sunshine. Сохраните изменения и подключитесь заново.'));
  if(mac)check('Audio Sink',d.sink!=='named',d.sink==='empty'?t('Empty','Пусто'):unset,
   t('Selected','Задано'),t('For the system mix, clear Audio Sink unless you intentionally use a dedicated device.',
      'Для системного звука очистите Audio Sink, если отдельное устройство не нужно.'),d.sink==='empty'?'ok':'unknown');
 }
 if(mac)check('Virtual HID Broker',o.broker,found,miss,
  t('Use the Gamepad step for installation, permissions and license checks.','Проверьте установку, права и лицензию в разделе «Геймпад».'));
 else if(o.legacy||d.driver==='vigem')check('ViGEmBus',o.vigem,found,miss,
  t('Open Gamepad to review the legacy driver and check joy.cpl.', 'Проверьте старый драйвер в разделе «Геймпад» и откройте joy.cpl.'));
 else if(d.driver==='virtualhid')check('Virtual HID Driver',o.driver,found,miss,
  t('Check the selected driver under Input. Review installation and licensing in Gamepad.', 'Проверьте драйвер в Input, установку и лицензию в разделе «Геймпад».'));
 else check(t('Pad driver','Драйвер'),o.driver||o.vigem,o.driver?'Virtual HID':'ViGEmBus',miss,
  t('Review the installed driver and Sunshine Input in Gamepad.', 'Проверьте драйвер и параметры Sunshine Input в разделе «Геймпад».'));
 return rows;
}

function doctor(o,mac){
 const demo=!!$('#demo');
 const rows=hostChecks(o,mac,state.ips.length>0);
 const name=t('Host checks','Проверка компьютера');
 $('#machine').textContent=name;
 const checks=$('#checks');checks.replaceChildren();
 for(const r of rows){
  const card=add('div','',checks,'finding '+r.kind);
  const title=add('div','',card,'check');
  add('span',r.name,title);add('b',r.detail,title,r.kind);
  if(r.help)add('p',r.help,card);
 }
 $('#tip').textContent=t('Checks use the default file and local process, port and driver information. Settings in memory may differ. Only the live exercise shows input reaching this browser.',
 'Проверяем основной файл, процесс, локальный порт и наличие драйвера. Запущенный сервер может использовать другие настройки. Проверьте ввод в этом окне.');
 const title=t('Stream Desktop with Direct input','Запустите Desktop в режиме Direct');
 const lead=h(title);
 lead.className='intro';
 document.body.classList.add('doctor-open');
 p(t('Focus this tab on the computer. Press and release A, B, X or Y on the Wii U GamePad. Follow the prompts using its left stick. Leave other controllers untouched.',
     'На компьютере откройте эту вкладку. Нажмите и отпустите A, B, X или Y на Wii U GamePad. Выполните подсказки левым стиком. Другие геймпады не трогайте.'));
 let active=true,seq=padSequence(),last='',video='',audio='',toneTimer=0,playing=false,heard=false;
 const panel=add('div','',page,'exercise');
 const sub=add('div','',panel,'step-label');
 const phase=add('strong','',panel);phase.id='prompt';phase.setAttribute('role','status');
 const marks=add('div','',panel,'progress');
 const dots=Array.from({length:6},()=>add('i','',marks));
 const pad=add('output','',panel);pad.id='pad';pad.setAttribute('aria-live','off');
 const controls=actions();
 const retry=button(controls,t('Restart input test','Проверить заново'),()=>{
  seq=padSequence();last='';update();
 });retry.id='retry-pad';
 const noPad=button(controls,t('No response','Нет реакции'),()=>{seq.interrupt('missing');update()});noPad.id='no-pad';
 const assist=add('div','',page,'note');assist.id='pad-help';
 const zoom=button(controls,'',()=>enlarge(!document.body.classList.contains('large-prompt')));
 zoom.id='zoom-pad';
 function enlarge(on){
  document.body.classList.toggle('large-prompt',on);
  zoom.textContent=on?t('Back to Doctor','К диагностике'):t('Larger prompts','Крупные подсказки');
  zoom.setAttribute('aria-pressed',String(on));
  if(on)window.scrollTo(0,0);
 }
 function escape(e){if(e.key==='Escape')enlarge(false)}
 window.addEventListener('keydown',escape);
 enlarge(false);
 // Demo controls are injected only into the offline preview build.

 const phases=ru?['Нажмите A, B, X или Y','Отпустите кнопку и стик','Левый стик вправо →','Отпустите стик','← Левый стик влево','Отпустите стик','Браузер получил команды']:
  ['Press A, B, X or Y','Release the button and stick','Left stick to the right →','Let go of the stick','← Left stick to the left','Let go of the stick','Browser received the sequence'];
 const errors={
  api:t('No controller access','Нет доступа к контроллерам'),lost:t('Controller disconnected','Связь с геймпадом прервалась'),
  timeout:t('Timed out after 45 seconds','Истекли 45 секунд'),missing:t('Check the input route','Проверьте режим ввода'),blur:t('Test paused','Проверка приостановлена')
 };
 function update(){
  const key=seq.phase+'/'+seq.error;
  if(last===key)return;
  last=key;
  const done=seq.phase===6;
  phase.textContent=errors[seq.error]||phases[seq.phase];
  panel.dataset.phase=seq.error||String(seq.phase);
  sub.textContent=(demo?'DEMO · GamePad  ·  ':'GamePad  ·  ')+(done?t('Sequence complete','Проверка пройдена'):(Math.min(seq.phase+1,6)+' / 6'));
  dots.forEach((v,i)=>v.classList.toggle('filled',i<seq.phase));
  noPad.hidden=done||!!seq.error;
  assist.hidden=!seq.error&&!done;
  if(done)assist.textContent=t('One controller completed every step. If only the GamePad was used, check the game’s player selection or Steam Input next. A local controller can also complete this test.',
    'Все шаги выполнены одним геймпадом. Если вы использовали только Wii U GamePad, проверьте номер игрока и Steam Input в игре. Местный контроллер тоже может пройти этот тест.');
  else if(seq.error==='blur')assist.textContent=t('Keep this tab visible and restart the test.', 'Оставьте вкладку открытой и запустите проверку заново.');
  else if(seq.error==='api')assist.textContent=t('Try a desktop browser with gamepad access, or use the system controller test below.', 'Попробуйте другой браузер на компьютере или откройте системную проверку ниже.');
  else if(seq.error)assist.textContent=t('On Wii U check Local pad test, enable GamePad and choose Direct. Turn off View only and DSU. ',
    'Проверьте кнопки на Wii U в Local pad test, включите GamePad и выберите Direct. Отключите View only и DSU. ')+
   (mac?t('Check broker permissions and activation. Remove the test controller, reconnect and try again.',
     'Проверьте права и активацию Broker. Удалите тестовый контроллер и подключитесь заново.'):
    t('Check Sunshine Input and its driver. In joy.cpl open Properties during the stream. Then reconnect.',
     'Проверьте Input и драйвер в Sunshine. Во время трансляции откройте свойства контроллера в joy.cpl. Подключитесь заново.'));
 }
 function disconnected(e){seq.lost(e.gamepad.index);update()}
 function blur(){if(seq.phase>0&&!seq.error){seq.interrupt('blur');update()}}
 window.addEventListener('gamepaddisconnected',disconnected);
 window.addEventListener('blur',blur);
 let stamp=-1;
 function sample(ms){
  if(!active)return;
  if((stamp<0||ms-stamp>=25)&&!document.hidden){
   stamp=ms;
   let line='';
   try{
    const pads=Array.from(navigator.getGamepads()).filter(g=>g&&g.connected!==false);
    if(document.hasFocus())seq.poll(pads,ms);
    const g=pads.find(g=>g.index===seq.locked)||pads[0];
    if(g)line='Pad '+(g.index+1)+'  ·  '+(g.buttons.flatMap((b,i)=>b.pressed?['B'+i]:[]).join(' ')||'—')+
     '  ·  XY  '+Array.from(g.axes).slice(0,2).map(n=>n.toFixed(2)).join('  ');
   }catch{seq.interrupt('api')}
   const display=line||t('Waiting for input…','Жду нажатия…');
   if(pad.textContent!==display)pad.textContent=display;
   update();
  }
  tick=requestAnimationFrame(sample)
 }
 update();tick=requestAnimationFrame(sample);
 if(!mac||o.broker)button(controls,mac?'Virtual HID Control':'joy.cpl',()=>run('gamepad'));
 // A local image or oscillator is only a stimulus. The viewer on the Wii U
 // confirms delivery and channel order. Neither check can pass automatically.
 add('hr','');h(t('Picture and sound on the GamePad','Изображение и звук на GamePad'));
 const track=add('div','',page,'motion');track.setAttribute('aria-hidden','true');
 add('b','L',track);const rail=add('div','',track);add('i','',rail);add('b','R',track);
 const movePrompt=p(t('Does the blue dot move on the GamePad?','Синяя точка движется на экране GamePad?'));
 const failures={video:mac?
  t('Allow Screen & System Audio Recording for Sunshine. Reopen it and try Desktop again.',
   'Разрешите Sunshine запись экрана и системного звука. Перезапустите его и снова откройте Desktop.'):
  t('Unlock the computer and check the captured display. Try H.264 SDR at 480p30.',
   'Разблокируйте компьютер, проверьте выбранный экран и попробуйте H.264 SDR при 480p30.'),
 audio:mac?t('Check GamePad volume, system audio permission and the Audio Sink setting on this Mac.',
  'Проверьте громкость GamePad, разрешение на запись системного звука и Audio Sink на Mac.'):
 t('Check GamePad volume, the default Windows output and audio streaming in Sunshine.',
  'Проверьте громкость GamePad, устройство вывода в Windows и передачу звука в Sunshine.')};
 function choices(kind,yes,no){
  const group=actions();group.id=kind+'-answers';
  group.setAttribute('role','group');
  const msg=add('div','',page,'note warn');msg.hidden=true;
  const set=v=>{
   if(kind==='video')video=v;else audio=v;
   for(const b of group.children)b.setAttribute('aria-pressed',String(b.value===v));
   msg.hidden=v!=='no';msg.textContent=failures[kind];
  };
  for(const [label,v] of [[yes,'yes'],[no,'no']])button(group,label,()=>set(v)).value=v;
  set('');return{group,reset:()=>set('')};
 }
 movePrompt.id='video-question';
 choices('video',t('Yes, moving','Да, движется'),t('No picture or frozen','Нет или картинка застыла')).group.setAttribute('aria-labelledby',movePrompt.id);
 const toneRow=actions();
 const play=button(toneRow,t('Play left, then right','Звук слева, затем справа'),tones,true);play.id='play-stereo';
 const soundHint=add('span',t('Listen on the GamePad','Слушайте на GamePad'),toneRow);soundHint.id='stereo-question';soundHint.setAttribute('role','status');
 const stereo=choices('audio',t('Correct on GamePad','Каналы верны'),t('Missing or reversed','Нет звука или каналы перепутаны'));
 stereo.group.setAttribute('aria-labelledby',soundHint.id);stereo.group.hidden=true;
 async function tones(){
  if(playing)return;
  playing=true;play.disabled=true;heard=false;stereo.reset();stereo.group.hidden=true;
  try{
   ctx??=new AudioContext();await ctx.resume();
   if(!active)return;
   if(ctx.state!=='running')throw Error();
   const base=ctx.currentTime+.06;
   for(let i=0;i<2;i++){
    const tone=ctx.createOscillator(),gain=ctx.createGain(),pan=ctx.createStereoPanner(),at=base+.83*i;
    tone.frequency.value=440+220*i;pan.pan.value=i?1:-1;gain.gain.setValueAtTime(0,at);gain.gain.linearRampToValueAtTime(.055,at+.015);gain.gain.linearRampToValueAtTime(0,at+.42);
    tone.connect(gain).connect(pan).connect(ctx.destination);tone.start(at);tone.stop(at+.45)
   }
   soundHint.textContent=t('Left','Слева');
   toneTimer=setTimeout(()=>{
    soundHint.textContent=t('Right','Справа');
    toneTimer=setTimeout(()=>{
     play.disabled=playing=false;
     soundHint.textContent=t('Both tones in that order?','Оба сигнала в этом порядке?');
     heard=true;stereo.group.hidden=false;
    },660);
   },875);
  }catch{
   play.disabled=playing=false;
   soundHint.textContent=t('Browser audio unavailable. Check output and retry.', 'Нет звука в браузере. Проверьте вывод и повторите.');
  }
 }
 add('hr','');
 h(t('Local report','Локальный отчёт'));
 p(t('The report includes the checks above and your answers. It excludes IP addresses, names, credentials and raw button data. Nothing is uploaded.',
    'В отчёте только результаты проверок и ваши ответы. Адреса, имена, пароли и отдельные нажатия не сохраняются. Отчёт никуда не отправляется.'));
 function report(){
  const answer=v=>v==='yes'?t('Confirmed','Подтверждено'):v==='no'?t('Issue','Проблема'):t('Unconfirmed','Нет ответа');
  return ['WarpU Doctor · RC3.9'+(demo?' · DEMO':''),mac?'macOS':o.legacy?'Windows 10':'Windows',
   ...rows.map(r=>r.name+' — '+r.detail),
   t('Input in browser','Ввод в браузере')+' — '+(seq.error?errors[seq.error]:seq.phase===6?phases[6]:t('Incomplete','Не завершено')),
   t('Source of input is unverified','Источник команд не определён'),
   t('Picture, user report','Изображение, ответ игрока')+' — '+answer(video),
   t('Stereo, user report','Стерео, ответ игрока')+' — '+answer(heard?audio:'')].join('\n')+'\n';
 }
 const download=button(actions(),t('Save report','Сохранить отчёт'),()=>{
  const a=document.createElement('a'), url=URL.createObjectURL(new Blob([report()],{type:'text/plain;charset=utf-8'}));
  a.href=url;a.download='WarpU-Doctor'+(demo?'-DEMO':'')+'.txt';a.click();setTimeout(()=>URL.revokeObjectURL(url),2000);
 });download.id='save-report';
 closeDoctor=()=>{
  active=false;clearTimeout(toneTimer);cancelAnimationFrame(tick);
  document.body.classList.remove('doctor-open','large-prompt');
  window.removeEventListener('keydown',escape);
  window.removeEventListener('gamepaddisconnected',disconnected);
  window.removeEventListener('blur',blur);
 };
}
