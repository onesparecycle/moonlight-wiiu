// SPDX-License-Identifier: GPL-3.0-or-later
const words={
  title:["WarpU Simulator","Симулятор WarpU"], local:["Offline preview","Автономная версия"],
  tour:["Explore WarpU","Знакомство с WarpU"],
  ready:["Tap the console, use the buttons below it, or jump to a screen. X opens the app grid on a paired computer.","Нажимайте на экран и кнопки под ним или выберите раздел. В главном меню X открывает список игр подключённого ПК."],
  tune:["Sample calibration uses synthetic measurements. B cancels this preview.","Калибровка использует вымышленные замеры. Кнопка B отменяет показ."],
  demo:["SIMULATED STREAM","ИМИТАЦИЯ СТРИМА"],
  stream:["Press L + R + Plus to open Quick controls.","Нажмите L + R + плюс для быстрого меню."],
  quick:["Use ↑ ↓ and A. Choose Disconnect to return. B resumes this simulation.","Выбор через ↑ ↓ и A. Disconnect вернёт в главное меню, B продолжит показ."],
  preview:["Compare colors on a Wii U. Release X to return to Quick controls.","Сравнить цвета можно на Wii U. Отпустите X, чтобы вернуться в меню игры."],
  pairing:["This PIN is an example. Press A to simulate approval on the host or B to cancel.","PIN вымышленный. Нажмите A для имитации подтверждения на ПК или B для отмены."],
  calibration:["Calibration","Калибровка"], appearance:["Appearance","Оформление"],
  lab:["Feature lab","Все настройки"], games:["Games","Игры"], doctor:["Doctor","Диагностика"], recovery:["Recovery","Восстановление"],
  home:["Home","Главная"], computers:["Computers","Компьютеры"], settings:["Settings","Настройки"],
  report:["Sample report","Пример отчёта"], help:["Help","Помощь"], address:["IP editor","Ввод IP"],
  scenario:["Scenario","Сценарий"], launcher:["Launch path","Способ запуска"],
  restart:["Restart","Перезапуск"], safe:["Safe mode","Безопасный"],
  keyboard:["Keyboard · Arrows, A/B/X/Y, ±, L/R. Enter selects, Esc returns, H opens Help. Shift + L/R sends ZL/ZR.","Клавиатура · Стрелки, A/B/X/Y, ±, L/R. Enter выбирает, Esc возвращает, H открывает помощь. Shift + L/R для ZL/ZR."],
  nopad:["A browser gamepad can be activated by pressing a button.","Для подключения геймпада к браузеру нажмите любую кнопку на нём."],
  pad:["Gamepad connected · A is on the right, B is below.","Геймпад подключён · A справа, B внизу."],
  blocked:["Gamepad access is unavailable here. Touch and keyboard still work.","Браузер не видит геймпад. Доступны сенсорный экран и клавиатура."],
  sd:["Virtual SD card · warpu.conf","Виртуальная SD-карта · warpu.conf"],
  private:["Editing here affects this tab only. Use example addresses. Save in WarpU with Minus, then read the virtual card to inspect the result. Reloading this page clears the card.","Изменения живут в этой вкладке. Используйте вымышленные адреса. Сохраните изменения кнопкой «−» в WarpU и прочитайте карту. Обновление страницы очищает карту."],
  apply:["Load & restart","Применить"], read:["Read card","Прочитать карту"], reset:["Reset example","Вернуть пример"], export:["Download text","Скачать текст"],
  saved:["Saved to the virtual card. Read the card to see the new file.","Сохранено на виртуальной карте. Нажмите «Прочитать карту» для просмотра."],
  loaded:["Parser warnings","Предупреждения парсера"],
  invalid:["Remove NUL characters and limit input to 32 KiB.","Уберите нулевые символы и сократите текст до 32 КиБ."],
  sources:["Source & licenses","Код и лицензии"],
  limitations:["Production menu in WebAssembly. Simulated hosts, pairing, streams and metrics. No network or SD access.","Меню приложения в WebAssembly. Компьютеры, сопряжение, стрим и замеры имитируются. Доступа к сети и карте нет."],
  failed:["The simulator could not start. Open the downloaded file in a browser with WebAssembly enabled.","Не удалось запустить симулятор. Откройте скачанный файл в браузере с поддержкой WebAssembly."]
};
const tips=[
  null,
  ["L/R changes sections. Try Right, Down, Y, X to explore a setting and its dependency. Plus saves to the virtual card.",
   "L/R меняют раздел. Попробуйте →, ↓, Y, X, чтобы увидеть зависимость и применить подсказку. Плюс сохраняет настройки на виртуальную карту."],
  ["X tests the virtual card. Try switching to the SD write blocked scenario and run it again.",
   "X проверяет виртуальную карту. Выберите сценарий с запретом записи и повторите тест."],
  ["With Desktop selected, press A then X to preview three short trials. All measurements here are simulated.",
   "Выберите Desktop. Кнопки A, затем X запустят три коротких прогона. Все замеры в симуляторе вымышленные."],
  ["To pin an app, go Home, press X, choose a tile and press Y. B then L3 returns to Games.",
   "Чтобы закрепить игру, на главном экране нажмите X, выберите игру и нажмите Y. Нажмите B, затем L3 для возврата к списку игр."],
  ["A selects an app. Y pins it for quick access under Games.",
   "A выбирает приложение. Y закрепляет его в разделе «Игры»."],
  ["Plus opens Calibration. The figures in this example are synthetic.",
   "Плюс открывает калибровку. В этом примере все цифры вымышленные."],
  ["Tap a row to preview. A saves to the virtual card. B cancels.",
   "Нажмите на строку для предпросмотра. A сохранит выбор на виртуальной карте, B отменит."],
  ["Try the left stick or the arrows to edit an address. Use invented values. No packets are sent.",
   "Попробуйте изменить адрес левым стиком или стрелками. Используйте вымышленные адреса. Симулятор не отправляет пакеты."],
  ["X opens Feature lab with more settings, interactions and conflict checks.",
   "Кнопка X открывает все настройки с подсказками о зависимостях и конфликтах."],
  ["These computers are simulated. Try Host offline to see what happens if discovery finds nothing.",
   "Компьютеры вымышленные. Выберите «Компьютер недоступен», чтобы увидеть результат неудачного поиска."]
];
const scenarios=[
  ["Paired computer","Подключённый компьютер"],["Pairing required","Требуется сопряжение"],
  ["No IP address","Нет IP-адреса"],["Socket unavailable","Ошибка сокета"],
  ["Host offline","Компьютер недоступен"],["No video after Play","Нет видео при запуске"],
  ["GamePad disabled","GamePad выключен"],["SD write blocked","Запись на SD закрыта"],
  ["Gaps in sample report","Задержки в примере отчёта"],["First launch","Первый запуск"]
];
const $=id=>document.getElementById(id);
const encoder=new TextEncoder(),decoder=new TextDecoder();
let language=Number(navigator.language?.startsWith("ru")||false);
const t=key=>words[key][language];
const example=[
  "# WarpU Simulator", "address = play.local", "address = studio.local", "default_host = 1",
  "app = Desktop", "width = 854", "height = 480", "fps = 60", "bitrate = 3500",
  "overlay = 2", "logs = 2", "auto_discover = true", ""
].join("\n");
const profile="warpu/warpu.conf";
const files=new Map([[profile,encoder.encode(example)]]);
const canvas=$("canvas"), buttons=Array.from(document.querySelectorAll("[data-key]"));
const scenario=$("scenario"),launcher=$("launcher"),editor=$("editor");
let core,ui,mode=-1,lastRound=-1,lastHint=-1,previous,gamepad="nopad",compiled;
const blankCard=new Map();
const activeCard=()=>scenario.selectedIndex===9?blankCard:files;
const pressed=new Map();
let touch=null, padButtons=0, ax=0, ay=0;
function translate() {
  document.documentElement.lang=language?"ru":"en";
  document.title=t("title");
  $("lang").textContent=language?"EN":"RU";
  for (const el of document.querySelectorAll("[data-t]")) el.textContent=t(el.dataset.t);
  for (const [i,label] of scenarios.entries()) {
    if (!scenario.options[i]) scenario.add(new Option());
    scenario.options[i].textContent=label[language];
  }
  $("gamepad").textContent=t(gamepad);
  if (core) $("feedback").textContent=t("loaded")+" · "+core.warnings();
  updateMode(true);
}
function updateMode(force=false) {
  const pref=core?.selected_language();
  if (pref>=0 && pref!==language) {language=pref;translate();return;}
  const next=core?.mode()||0;
  const round=core?.round_number()||0;
  const hint=core?.hint()||0;
  if (mode===next && !force && lastRound===round && hint===lastHint) return;
  lastRound=round;lastHint=hint;
  mode=next;
  const tuning=core?.tuning() && mode===1;
  $("context").textContent=!mode && tips[hint] ? tips[hint][language] :
     t(tuning?"tune":["ready","stream","quick","pairing","preview"][mode]);
  $("scene").querySelector("p").textContent=t(tuning?"tune":mode===4?"preview":"stream");
  $("play").hidden=mode!==1 || tuning;
  $("scene").hidden=mode!==1&&mode!==2&&mode!==4;
  $("screen").dataset.playing=mode===4?1:mode;
  $("active").textContent=tuning ? t("calibration")+" · "+round+"/3" :
     $("scene").hidden ? "" : ui.text(core.app());
  for (const button of document.querySelectorAll("[data-go]")) button.disabled=mode!==0;
}
function fail(error) {
  core=null;
  $("fail").hidden=false;
  $("fail").textContent=t("failed");
  console.error(error);
}
function tick(force=false) {
  if (!core) return;
  let hold=padButtons;
  for (const key of pressed.values()) hold|=key;
  if (previous!==hold || force) {
    for (const b of buttons) b.classList.toggle("active", !!(hold & +b.dataset.key));
    previous=hold;
  }
  try {
    core.tick(performance.now()>>>0,hold,touch?.x??-1,touch?.y??-1,ax,ay);
    updateMode();
  } catch(e) {fail(e);}
}
function start(safe=false) {
  try {
    if(!compiled) compiled=new WebAssembly.Module(moduleBytes);
    pressed.clear(); padButtons=ax=ay=0; touch=null;
    const fault=scenario.selectedIndex;
    const memory=()=>core.memory;
    ui=renderer(canvas,memory);
    const sd=activeCard();
    const card=sdCard(memory,sd,fault===7,()=>{$("feedback").textContent=t("saved");});
    core=new WebAssembly.Instance(compiled,{ui,wasi_snapshot_preview1:card}).exports;
    core._initialize();
    if (!sd.has("warpu/runtime/ui.bin")) core.language(language);
    core.start(fault,launcher.selectedIndex,safe?2:0);
    $("build").textContent=ui.text(core.version());
    $("fail").hidden=true;
    $("feedback").textContent=t("loaded")+" · "+core.warnings();
    tick(true);
    updateMode(true);
  } catch(e) {fail(e);}
}
function read() { editor.value=decoder.decode(activeCard().get(profile)); $("feedback").textContent=""; }
function toConsole() {
  if ($("screen").getBoundingClientRect().top<0) $("screen").scrollIntoView({block:"start"});
}
function apply() {
  const data=encoder.encode(editor.value);
  if (data.length>32768 || editor.value.includes("\0")) {
    $("feedback").textContent=t("invalid");
    return;
  }
  activeCard().set(profile,data);
  start(); toConsole();
}
$("lang").onclick=()=>{language=1-language;core?.language(language);translate();tick(true);};
$("apply").onclick=apply;
$("read").onclick=read;
$("reset").onclick=()=>{editor.value=example;apply();};
$("download").onclick=()=>{
  const a=document.createElement("a");
  a.href=URL.createObjectURL(new Blob([editor.value],{type:"text/plain;charset=utf-8"}));
  a.download="warpu.conf.example"; a.click(); setTimeout(()=>URL.revokeObjectURL(a.href),3000);
};
$("safe").onclick=()=>{start(true);toConsole();};
$("restart").onclick=launcher.onchange=()=>{start();toConsole();};
scenario.onchange=()=>{read();start();toConsole();};
for(const b of document.querySelectorAll("[data-go]")) b.onclick=()=>{
  if (core && !mode) {core.action(+b.dataset.go);tick(true);toConsole();}
};
function pulse(key) { pressed.set("pulse",key);tick();pressed.delete("pulse");tick(); }
$("combo").onclick=()=>{pulse(256|512|2048);toConsole();};
// Escape returns to the console after changing a scenario by keyboard.
for (const el of [scenario,launcher]) el.addEventListener("change",()=>el.blur());
const keyMap={
  ArrowUp:16,ArrowDown:32,ArrowLeft:64,ArrowRight:128,
  Enter:1,Escape:2,KeyA:1,KeyB:2,KeyX:4,KeyY:8,KeyL:256,KeyR:512,Minus:1024,Equal:2048,
  NumpadSubtract:1024,NumpadAdd:2048,KeyH:16384,KeyG:32768
};
window.addEventListener("keydown",ev=>{
  if (ev.target.matches("textarea,input,select") || ev.altKey || ev.metaKey || ev.ctrlKey) return;
  if (ev.code==="KeyQ" && mode===1 && !ev.repeat) { ev.preventDefault(); pulse(256|512|2048); return; }
  if (ev.code==="Enter" && ev.target.matches("button:focus-visible,summary")) return;
  let key=keyMap[ev.code];
  if (!key) return;
  ev.preventDefault();
  if (ev.repeat) return;
  if(ev.shiftKey && key===256) key=8192;
  if(ev.shiftKey && key===512) key=4096;
  pressed.set(ev.code,key);tick();
});
window.addEventListener("keyup",ev=>{if(pressed.delete(ev.code))tick();});
window.addEventListener("blur",()=>{pressed.clear();touch=null;padButtons=ax=ay=0;tick();});
for (const b of buttons) {
  b.addEventListener("pointerdown",ev=>{
    ev.preventDefault();b.setPointerCapture(ev.pointerId);
    pressed.set(ev.pointerId,+b.dataset.key);tick();
  });
  const release=ev=>{if(pressed.delete(ev.pointerId))tick();};
  for (const event of ["pointerup","pointercancel","lostpointercapture"]) b.addEventListener(event,release);
  b.addEventListener("click",ev=>{if(ev.detail===0)pulse(+b.dataset.key);});
}
function point(ev) {
  const r=canvas.getBoundingClientRect();
  touch={id:ev.pointerId,x:Math.min(1279,Math.max(0,Math.floor((ev.clientX-r.left)*1280/r.width))),
         y:Math.min(719,Math.max(0,Math.floor((ev.clientY-r.top)*720/r.height)))};
  tick();
}
canvas.addEventListener("pointerdown",ev=>{
  if(touch || mode!==0)return;
  ev.preventDefault();canvas.setPointerCapture(ev.pointerId);point(ev);
});
canvas.addEventListener("pointermove",ev=>{if(ev.pointerId===touch?.id)point(ev);});
for(const event of ["pointerup","pointercancel","lostpointercapture"])
  canvas.addEventListener(event,ev=>{if(ev.pointerId===touch?.id){touch=null;tick();}});
const gameKeys=[2,1,8,4,256,512,8192,4096,1024,2048,32768,16384,16,32,64,128];
function frame() {
  let pad=null, status="nopad";
  if(document.hasFocus()){
    try { pad=Array.from(navigator.getGamepads()).find(p=>p?.connected && p.mapping==="standard"); }
    catch { status="blocked"; }
  }
  padButtons=ax=ay=0;
  if(pad) {
    status="pad";
    gameKeys.forEach((v,i)=>{if(pad.buttons[i]?.pressed)padButtons|=v;});
    ax=pad.axes[0]||0;ay=-(pad.axes[1]||0);
  }
  if(gamepad!==status){gamepad=status;$("gamepad").textContent=t(status);}
  tick();requestAnimationFrame(frame);
}
translate();read();start();requestAnimationFrame(frame);
