// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const $=q=>document.querySelector(q), page=$('#page');
let key=location.hash.slice(1);
try{ if(key) sessionStorage.setItem('WarpU',key); else key=sessionStorage.getItem('WarpU')||'' }catch{}
history.replaceState(null,'',location.pathname);
let ru=navigator.language.startsWith('ru'), step=0, busy=false, state=null, selected='', pending='', tick, ctx;
const t=(a,b)=>ru?b:a;
function add(tag,text,parent=page,cls=''){
 const e=document.createElement(tag);e.className=cls;e.textContent=text;parent.append(e);return e;
}
const p=text=>add('p',text), h=text=>add('h2',text), note=text=>add('div',text,page,'note');
function list(...items){const ol=add('ol','');items.forEach(text=>add('li',text,ol))}
function actions(){return add('div','',page,'actions')}
function button(parent,text,fn,primary=false){
 const el=add('button',text,parent,primary?'primary':'');el.onclick=fn;return el;
}
function link(text,url){
 const a=add('a',text);a.href=url;a.target='_blank';a.rel='noopener noreferrer';
}
function status(text='',cls=''){
 const el=$('#status');el.textContent=text;el.hidden=!text;el.className=cls;
}
async function request(action,profile=''){
 const r=await fetch('/session',{method:'POST',credentials:'omit',cache:'no-store',redirect:'error',
 headers:{'X-WarpU':key,'Content-Type':'application/json'},body:JSON.stringify({action,profile,lang:ru?'ru':'en'})});
 if(!r.ok)throw Error(t('Reopen WarpU Setup to start a new local session.','Заново откройте WarpU Setup на компьютере.'));
 const data=await r.json();if(data.error)throw Error(data.error);return data;
}
function end(){
 try{sessionStorage.removeItem('WarpU')}catch{}
 cancelAnimationFrame(tick);
 document.querySelectorAll('button').forEach(b=>b.disabled=true);
 $('.layout').hidden=$('nav').hidden=$('footer').hidden=true;
 $('#title').textContent=t('Setup closed','Мастер закрыт');status(t('You can close this tab.','Эту вкладку можно закрыть.'));
}
async function run(action){
 if(busy)return;
 busy=true;const download=['install','driver','broker'].includes(action);
 status(download?t('Downloading and checking SHA-256. Keep this window open. The system installer may appear in another window.','Скачиваю и проверяю SHA-256. Оставьте окно открытым. Установщик может появиться в другом окне.'):t('Checking this computer…','Проверяю компьютер…'),'wait');
 document.querySelectorAll('button,select').forEach(b=>{b.dataset.lock=b.disabled?'1':'0';b.disabled=true});
 let fresh=false;
 try{
  let result='';
  if(action!=='inspect'){
   const r=await request(action,['apply','export'].includes(action)?selected:'');
   if(r.closed){end();return}
   result=r.message;
  }
  state=await request('inspect');fresh=true;
  if(!selected)selected=state.host.os==='darwin'?'macos':state.host.profile||'';
  status(result);
 }catch(e){status(e instanceof TypeError?t('Connection lost. Reopen WarpU Setup.','Связь с мастером прервана. Снова откройте WarpU Setup.'):e.message,'warn')}
 finally{
  busy=false;
  if(!$('.layout').hidden){
   document.querySelectorAll('[data-lock]').forEach(b=>b.disabled=b.dataset.lock==='1');
   if(fresh)draw();
  }
 }
}
function ask(row,action,text,detail,primary=true){
 const b=button(row,text,()=>{
  pending=action;$('#ask').textContent=text;$('#explain').textContent=detail;
  $('#cancel').textContent=t('Cancel','Отмена');$('#allow').textContent=t('Continue','Продолжить');
  $('dialog').showModal();$('#cancel').focus()
 },primary);
 b.dataset.action=action;return b;
}
$('#allow').onclick=()=>{$('dialog').close();run(pending)};
$('#cancel').onclick=()=>$('dialog').close();
$('#refresh').onclick=()=>run('inspect');
$('#quit').onclick=()=>run('close');
$('#lang').onclick=()=>{ru=!ru;draw()};
function move(n){
 if(!state||busy)return;
 if(n===5){run('close');return}
 step=n;status();draw();$('#title').focus();window.scrollTo(0,0);
}
$('#back').onclick=()=>move(step-1);$('#next').onclick=()=>move(step+1);
function install(o,mac){
 const v=mac?'v2026.1222.2918':o.legacy?'v2025.924.154138':'v2026.914.233613';
 const found=o.sunshine||o.running||o.config;
 h(found?t('Check your Sunshine installation','Проверим установленный Sunshine'):t('Your computer runs the game','Игра запускается на компьютере'));
 p(t('Sunshine sends the picture and sound to your Wii U. WarpU returns your button presses. Connect both machines to the same home router.','Sunshine передаёт изображение и звук на Wii U. WarpU отправляет нажатия обратно. Подключите оба устройства к одному домашнему роутеру.'));
 if(!o.supported)note(o.reason||t('Use Windows x64 or an Apple silicon Mac with macOS 15+.','Нужна Windows x64 или Mac с процессором Apple и macOS 15+.'));
 else if(!found){
  const pin='Sunshine '+v+' · '+(mac?'Apple silicon · DMG':o.legacy?'Windows 10 x64 · EXE':'Windows 11 x64 · MSI');
  add('h3',pin);
  p(mac?t('Preview release with Mac controller support. If Finder opens the disk, drag Sunshine to Applications.','Предварительный выпуск с поддержкой геймпада. Если Finder покажет образ диска, перетащите Sunshine в «Программы».'):o.legacy?
  t('Old compatibility build for Windows 10. Review the release before deciding whether to install it.','Архивная версия для совместимости с Windows 10. Перед установкой проверьте описание выпуска.'):
  t('Finish the Windows installer and allow the service only on your private network.','Завершите установку Sunshine в Windows и разрешите доступ только в частной сети.'));
  ask(actions(),'install',t('Get Sunshine','Установить Sunshine'),pin+'. '+t('Download from GitHub Releases, verify the pinned checksum and open the installer. Approve only expected operating system prompts.','Мастер скачает файл с GitHub Releases, сверит контрольную сумму и запустит установку. Проверьте запросы операционной системы.'));
 }else if(!o.sunshine)note(t('An existing configuration or service was detected. Check the original location before installing a second copy.','Найдена работающая служба или конфигурация. Проверьте, где находится установленная копия.'));
 if(o.sunshine&&!o.running)button(actions(),mac?t('Start Sunshine','Запустить Sunshine'):t('Open Services','Открыть службы'),()=>run('start'),true);
 add('hr','');link(t('Official release notes','Описание выпуска'), 'https://github.com/SunshineStream/Sunshine/releases/tag/'+v);
 note(t('After installation, choose Check again. Open Sunshine locally and create a unique login. Keep that password and your pairing PIN inside Sunshine.','После установки нажмите «Проверить». Откройте Sunshine и создайте отдельный пароль. Пароль и PIN-код вводите только в Sunshine.'));
 if(o.web)link(t('Open local Sunshine','Открыть Sunshine'), 'https://localhost:47990');
}
function controller(o,mac){
 h(t('Make the GamePad visible to games','Чтобы игра увидела GamePad'));
 p(t('A virtual controller translates button presses into a gamepad the computer understands. For your first test select Direct in WarpU Settings.','Виртуальный контроллер превращает нажатия в команды обычного геймпада. Для первой проверки выберите Direct в настройках WarpU.'));
 const installed=mac?o.broker:o.driver;
 if(mac){
  list(t('Install Virtual HID Broker. This preview needs a separate machine license.','Установите Virtual HID Broker. Для этой предварительной версии нужна отдельная лицензия на компьютер.'),
  t('In the downloaded disk image, review and open Install libvirtualhid.command. macOS requests administrator approval.','На открывшемся диске проверьте и запустите Install libvirtualhid.command. macOS запросит права администратора.'),
  t('In Privacy & Security allow VirtualHIDBroker.app under Device Control and Data Access or Accessibility. Restart and activate in Virtual HID Control.','В «Конфиденциальности и безопасности» разрешите VirtualHIDBroker.app управление устройствами или универсальный доступ. Перезапустите Mac и активируйте лицензию в Virtual HID Control.'));
 }else{
  p(t('Windows can use an existing ViGEmBus driver for Xbox 360 or DS4. It has reached end of life. The newer Virtual HID Driver requires a paid license.','Если ViGEmBus уже есть, Windows может использовать его в режиме Xbox 360 или DS4. Поддержка ViGEmBus завершена. Для нового Virtual HID Driver нужна платная лицензия.'));
  if(o.legacy)note(t('For this Windows 10 build check the ViGEmBus setup in Sunshine. The new driver requires a newer release.','В этой версии для Windows 10 проверьте настройку ViGEmBus в Sunshine. Новому драйверу нужен более свежий выпуск.'));
  else p(t('In Sunshine → Configuration → Input enable the controller and select your installed driver. Reboot after a driver change.','В Sunshine → Configuration → Input включите контроллер и выберите установленный драйвер. После установки перезагрузите компьютер.'));
 }
 const row=actions();
 if(o.supported&&!installed&&!o.legacy)ask(row,mac?'broker':'driver',mac?t('Get Broker','Скачать Broker'):t('Get HID Driver','Установить HID Driver'),(mac?'libvirtualhid v2026.1221.331.14':'Virtual HID Driver v2026.914.1218.10')+'. '+t('Download, verify and open the official package. This optional component needs a separate license. No purchase will be made.','Мастер скачает, проверит и откроет официальный пакет. Компонент требует отдельной лицензии. Покупка не совершается.'));
 if(!mac||installed)button(row,mac?'Virtual HID Control':'joy.cpl',()=>run('gamepad'));
 note(t('Installed does not confirm activation. You can also play using a controller paired directly to this computer.','После установки проверьте активацию. Для игры также подойдёт контроллер, подключённый напрямую к компьютеру.'));
}
function configure(o,mac){
 h(t('Set up video and sound','Настройка видео и звука'));
 p(mac?t('Allow Sunshine to record the screen and system audio in Privacy & Security. Enable Local Network. Clear Audio Sink for the Mac stereo mix.','В «Конфиденциальности и безопасности» разрешите Sunshine запись экрана, системного звука и доступ к локальной сети. Очистите Audio Sink, чтобы слышать звук Mac.'):
 t('Choose the graphics card driving your display. Unsure? Leave Auto in Sunshine and skip this step. Start with a 60 Hz SDR screen.','Выберите видеокарту, к которой подключён монитор. Сомневаетесь? Оставьте Auto в Sunshine и пропустите этот шаг. Начните с экрана в режиме SDR, 60 Гц.'));
 const title=add('label',t('Encoder profile','Профиль кодировщика'));title.htmlFor='profile';
 const select=add('select','');select.id='profile';
 const choices=mac?[['macos','Apple · VideoToolbox']]:[['',t('Keep current settings','Оставить как есть')],['windows-nvidia','NVIDIA · NVENC'],['windows-amd','AMD · AMF'],['windows-intel','Intel · Quick Sync']];
 for(const [id,label] of choices)select.add(new Option(label,id,false,id===selected));
 select.onchange=()=>{selected=select.value;status();draw();$('#profile').focus()};
 if(!selected||!state.profiles[selected])return;
 add('pre',state.profiles[selected].split('\n').filter(line=>line&&!line.startsWith('#')).join('\n'));
 const a=actions(),allow=o.sunshine&&o.config&&o.supported&&!o.running;
 if(allow)ask(a,'apply',t('Back up & apply','Сохранить копию и применить'),t('Update the displayed keys in sunshine.conf and keep a backup beside it. Restart Sunshine afterwards.','Мастер изменит показанные параметры в sunshine.conf и оставит резервную копию рядом. Затем запустите Sunshine.')+(mac?t(' The Mac profile also clears Audio Sink to capture system audio.',' Профиль Mac также очистит Audio Sink для записи системного звука.'):''));
 button(a,t('Export settings','Экспортировать'),()=>run('export'),!allow);
 note(allow?t('For rollback, stop Sunshine and restore the saved copy. If the file is protected, use Export.','Для отката остановите Sunshine и восстановите копию. Если файл защищён, используйте экспорт.'):
 t('Export writes a fragment to Downloads. Copy these values into Sunshine settings. To apply directly, first save settings in Sunshine, stop its service or quit the app, then check again. The file must be writable.','Экспорт сохранит фрагмент в «Загрузки». Перенесите значения в настройки Sunshine. Для автоматического применения сначала сохраните настройки в Sunshine, остановите службу или закройте приложение и нажмите «Проверить». Файл должен быть доступен для записи.'));
}
function pair(o,mac){
 h(t('Connect your Wii U','Подключение Wii U'));
 p(t('Use the private address on the same home network as your console. A VPN or virtual machine can add extra addresses.','Используйте адрес в той же домашней сети, что и консоль. VPN и виртуальные машины могут добавить другие адреса.'));
 add('output',state.ips.join('   ·   ')||t('No private IPv4 address found','Нет локального адреса IPv4'));
 if(!o.running&&o.sunshine)button(actions(),mac?t('Start Sunshine','Запустить Sunshine'):t('Open Services','Открыть службы'),()=>run('start'),true);
 if(o.web)link(t('Open local Sunshine','Открыть Sunshine'), 'https://localhost:47990');
 list(t('Launch the WarpU icon from the Wii U Menu under Aroma. Keep the WUHB in sd:/wiiu/apps/warpu/.','Запустите WarpU из меню Wii U в Aroma. Файл WUHB должен быть в sd:/wiiu/apps/warpu/.'),
 t('Press Up on Home and choose your computer, or enter its address with Y. Press A to pair.','На главном экране нажмите вверх и выберите компьютер. Кнопка Y позволяет ввести адрес вручную. Нажмите A для сопряжения.'),
 t('Enter the shown PIN in Sunshine → PIN on this computer. Launch Desktop with Direct input.','Введите показанный код в разделе PIN в Sunshine на этом компьютере. Запустите Desktop с режимом ввода Direct.'));
 note(t('No computer listed? Check Ethernet and the private-network firewall rule for Sunshine. No router port forwarding is required.','Список пуст? Проверьте Ethernet и разрешение для Sunshine в брандмауэре частной сети. Пробрасывать порты на роутере не требуется.'));
}
function test(o,mac){
 h(t('Try a button during a stream','Проверка во время трансляции'));
 p(t('Stream Desktop, focus this tab and press a GamePad button. Move the left stick. A local controller can also appear here.','Запустите Desktop, выберите эту вкладку и нажмите кнопку GamePad. Подвигайте левый стик. Здесь видны и геймпады, подключённые к компьютеру.'));
 const pad=add('output','');pad.id='pad';pad.setAttribute('aria-live','off');
 let active=0,stamp=0;
 function sample(ms){
  if(ms-stamp>=60){
   stamp=ms;
   let line='';
   try{
    const pads=Array.from(navigator.getGamepads()).filter(Boolean);
    for(const g of pads){
     const down=g.buttons.flatMap((b,i)=>b.pressed?[i]:[]);
     if(down.length||Array.from(g.axes).some(a=>Math.abs(a)>.18))active=g.index;
    }
    const g=pads.find(g=>g.index===active)||pads[0];
    if(g)line='Pad '+(g.index+1)+'   '+(g.buttons.flatMap((b,i)=>b.pressed?['B'+i]:[]).join(' ')||'—')+'   XY  '+Array.from(g.axes).slice(0,2).map(n=>n.toFixed(2)).join('  ');
   }catch{line=t('Gamepad API unavailable','Браузер не видит контроллеры')}
   pad.textContent=line||t('Waiting for a controller…','Ожидание геймпада…');
  }
  tick=requestAnimationFrame(sample)
 }tick=requestAnimationFrame(sample);
 const a=actions();
 button(a,t('Play left, then right','Звук слева, затем справа'),async()=>{
  try{
   ctx??=new AudioContext();await ctx.resume();
   for(let i=0;i<2;i++){
    const tone=ctx.createOscillator(),gain=ctx.createGain(),pan=ctx.createStereoPanner(),at=ctx.currentTime+.05+.72*i;
    tone.frequency.value=440+220*i;pan.pan.value=i?1:-1;gain.gain.setValueAtTime(0,at);gain.gain.linearRampToValueAtTime(.055,at+.015);gain.gain.linearRampToValueAtTime(0,at+.36);
    tone.connect(gain).connect(pan).connect(ctx.destination);tone.start(at);tone.stop(at+.38)
   }
  }catch{status(t('Audio blocked. Check the browser output.','Проверьте разрешение на звук в браузере.'),'warn')}
 },true);
 if(!mac||o.broker)button(a,mac?'Virtual HID Control':'joy.cpl',()=>run('gamepad'));
 note(mac?t('No input? Check broker activation and permissions. If sounds are missing, check Screen & System Audio Recording and Audio Sink.','Нет ввода? Проверьте активацию и разрешения Broker. Нет звука? Проверьте доступ к записи экрана и системного звука и поле Audio Sink.'):
 t('No input? Try joy.cpl during the stream. If the pad works there, check the game’s player slots and Steam Input. Otherwise check the Sunshine driver and Direct mode.','Нет ввода? Откройте joy.cpl во время стрима. Если там видны нажатия, проверьте номер игрока и Steam Input. Иначе проверьте драйвер в Sunshine и режим Direct.'));
}
function draw(){
 if(!state)return;
 cancelAnimationFrame(tick);
 const o=state.host,mac=o.os==='darwin',platform=mac?'macOS':o.legacy?'Windows 10':'Windows';
 document.documentElement.lang=ru?'ru':'en';$('#lang').textContent=ru?'EN':'RU';
 $('#quit').textContent=t('Close','Закрыть');$('#refresh').textContent=t('Check again','Проверить');
 $('#machine').textContent=t('This computer','Этот компьютер');
 $('#kicker').textContent=platform+'  ·  '+o.version+'  ·  '+o.arch;
 const short=ru?['Сервер','Геймпад','Профиль','Связь','Тест']:['Host','Gamepad','Profile','Pair','Test'];
 const titles=ru?['Подготовим компьютер','Настроим управление','Картинка и звук','Связь с консолью','Проверим вместе']:['Prepare your computer','Connect a controller','Picture and sound','Pair the console','Test the connection'];
 $('#title').textContent=titles[step];$('nav').replaceChildren();page.replaceChildren();
 short.forEach((v,i)=>{const b=button($('nav'),v,()=>move(i));b.prepend(add('b',i+1,b));if(i===step)b.setAttribute('aria-current','step')});
 const checks=$('#checks');checks.replaceChildren();
 function row(label,yes,ok=t('Found','Найдено'),no=t('Check','Проверить')){
  const r=add('div','',checks,'check');add('span',label,r);add('b',yes?ok:no,r,yes?'ok':'')
 }
 row('Sunshine',o.sunshine);row('localhost:47990',o.web,t('Responding','Доступен'),t('No reply','Нет ответа'));
 row('sunshine.conf',o.config);row(mac?'Virtual HID Broker':'Virtual HID Driver',mac?o.broker:o.driver);
 if(!mac)row('ViGEmBus',o.vigem,t('Found','Найдено'),t('Optional','Необязателен'));
 $('#tip').textContent=t('Local setup only. Nothing installs until you confirm. Setup closes after 30 minutes of inactivity.','Мастер работает на этом компьютере. Установка начнётся только после подтверждения. Через 30 минут бездействия мастер закроется.');
 $('#back').textContent=t('Back','Назад');$('#back').disabled=step===0;
 $('#next').textContent=step===4?t('Finish','Готово'):t('Next','Далее')+'  ›';
 $('#step').textContent=t('Step ','Шаг ')+(step+1)+' / 5';
 [install,controller,configure,pair,test][step](o,mac);
}
run('inspect');
