// Webpagina die de ESP32 serveert. Gewone HTML/CSS/JS in één string.
#pragma once
#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="nl">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>LED Lab</title>
<style>
  :root{--bg:#14110f;--card:#211c18;--line:#3a322b;--txt:#f3ebe3;--mut:#a8998b;--acc:#ff9a3c}
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
  body{margin:0;background:var(--bg);color:var(--txt);font:15px/1.4 system-ui,-apple-system,sans-serif;
       display:flex;justify-content:center}
  main{width:100%;max-width:520px;padding:16px;display:flex;flex-direction:column;gap:14px}
  h1{font-size:20px;margin:4px 0 0;display:flex;justify-content:space-between;align-items:center}
  h1 small{font-size:12px;color:var(--mut);font-weight:400}
  .card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px}
  .lbl{font-size:12px;color:var(--mut);text-transform:uppercase;letter-spacing:.06em;margin-bottom:8px}
  #grid{display:grid;gap:8px;touch-action:none;user-select:none;margin:0 auto}
  .cell{aspect-ratio:1/2.4;border-radius:999px;background:#000;border:1px solid #4a4038;
        transition:background-color .12s linear;box-shadow:0 0 14px var(--glow,transparent)}
  .modes{display:grid;grid-template-columns:repeat(auto-fill,minmax(92px,1fr));gap:8px}
  button{font:inherit;color:var(--txt);background:#2c2520;border:1px solid var(--line);border-radius:10px;
         padding:10px 8px;cursor:pointer}
  button.on{background:var(--acc);border-color:var(--acc);color:#1a0f05;font-weight:600}
  .row{display:flex;align-items:center;gap:10px;margin:8px 0}
  .row span{width:90px;color:var(--mut)}
  input[type=range]{flex:1;accent-color:var(--acc)}
  .sw{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
  .sw i{width:34px;height:34px;border-radius:50%;border:2px solid var(--line);cursor:pointer}
  input[type=color]{width:44px;height:38px;border:none;background:none;padding:0}
  .hint{color:var(--mut);font-size:13px;margin:8px 0 0;text-align:center}
  .tools{display:flex;gap:8px;margin-top:10px}
  .tools button{flex:1}
  #status{display:flex;justify-content:space-between;align-items:center;gap:10px}
  #statusTxt{font-weight:600}
  #clock{color:var(--mut);font-variant-numeric:tabular-nums}
  .week{display:grid;grid-template-columns:24px minmax(0,1fr) minmax(0,1fr);gap:6px 8px;align-items:center;font-size:14px}
  .week b{color:var(--mut);font-weight:500}
  .rng{display:flex;gap:4px;align-items:center}
  .rng input{flex:1;min-width:0;background:#2c2520;color:var(--txt);border:1px solid var(--line);border-radius:8px;padding:6px 4px;font:inherit;font-size:13px}
  .rng input::-webkit-calendar-picker-indicator{display:none}
  summary{cursor:pointer;display:flex;justify-content:space-between;align-items:baseline;gap:10px}
  summary .lbl{margin:0} summary .lbl::before{content:'▸ '} details[open] summary .lbl::before{content:'▾ '}
  summary::-webkit-details-marker{display:none}
  .sum{font-size:13px;color:var(--mut);text-align:right}
  .hol{display:flex;flex-wrap:wrap;gap:6px;margin-top:10px}
  .hol input{flex:1 1 118px;min-width:0;background:#2c2520;color:var(--txt);color-scheme:dark;border:1px solid var(--line);border-radius:8px;padding:6px;font:inherit;font-size:13px}
  @media (min-width:900px){.hol input.nm{flex:2 1 130px}}
  @media (max-width:899px){.hol input.nm{flex-basis:100%}}
  .hol button{padding:4px 11px}
  #text{flex:3;min-width:0;background:#2c2520;color:var(--txt);border:1px solid var(--line);border-radius:10px;padding:10px;font:inherit;font-size:16px;text-transform:uppercase}
  .two{display:flex;gap:8px;margin-top:10px}.two button{flex:1}
  [hidden]{display:none!important}
  .col{display:contents}   /* telefoon: alles onder elkaar */
  @media (min-width:900px){
    main{max-width:1800px;padding:20px 24px;display:grid;gap:16px;align-items:start;
         grid-template-columns:minmax(210px,.8fr) minmax(270px,1.3fr) minmax(350px,1.2fr);
         grid-template-areas:"head status status" "panel ctl sched"}
    h1{grid-area:head;align-self:center;margin:0;font-size:24px}
    #status{grid-area:status;padding:10px 16px;min-height:60px}
    #panel{grid-area:panel;position:sticky;top:16px}
    .col{display:flex;flex-direction:column;gap:16px;min-width:0}
    #ctl{grid-area:ctl} #sched{grid-area:sched}
    #grid{--h:clamp(340px,calc(100vh - 210px),820px);height:var(--h);width:min(100%,calc(var(--h)*.36))!important;
          grid-auto-rows:1fr}
    #panel:has(#paintTools:not([hidden])) #grid{--h:clamp(340px,calc(100vh - 275px),820px)}
    .cell{aspect-ratio:auto;min-height:0;cursor:pointer}
    button:hover:not(.on){background:#3a3029}
    .sw i:hover{border-color:var(--txt)}
  }
  #dot{width:9px;height:9px;border-radius:50%;background:#555;display:inline-block;margin-left:6px}
</style>
</head>
<body>
<main>
  <h1>LED Lab <small>verbinding<span id="dot"></span></small></h1>

  <div class="card" id="status">
    <div><div id="statusTxt">…</div><div id="clock"></div></div>
    <button id="resume" hidden>Terug naar rooster</button>
  </div>

  <div class="card" id="panel">
    <div id="grid"></div>
    <p class="hint" id="hint">Tik op een vakje voor een rimpeling</p>
    <div class="tools" id="paintTools" hidden>
      <button id="erase">Gum</button>
      <button id="fill">Alles vullen</button>
      <button id="clear">Wissen</button>
    </div>
  </div>

  <div class="col" id="ctl">
  <div class="card">
    <div class="lbl">Modus</div>
    <div class="modes" id="modes"></div>
    <div id="textTools" hidden>
      <form class="two" id="textForm"><input id="text" maxlength="32" placeholder="Bijvoorbeeld OPEN" autocomplete="off" enterkeyhint="go"><button id="textGo">Tonen</button></form>
      <div class="two"><button id="ts0">Letter voor letter</button><button id="ts1">Schuiven</button></div>
      <p class="hint">Korte woorden lees je het best. Kleur en snelheid kies je hieronder.</p>
    </div>
  </div>

  <div class="card">
    <div class="lbl">Kleur</div>
    <div class="sw" id="sw">
      <input type="color" id="color" value="#ff8c28">
    </div>
    <div class="row"><span>Helderheid</span><input type="range" id="bri" min="0" max="255"></div>
    <div class="row"><span>Snelheid</span><input type="range" id="speed" min="1" max="100"></div>
  </div>

  <div class="card">
    <div class="lbl">Automatisch wisselen</div>
    <div class="row">
      <button id="auto">Uit</button>
      <span style="width:auto">elke</span>
      <input type="range" id="autoMin" min="1" max="30">
      <span id="autoMinTxt" style="width:60px;white-space:nowrap">5 min</span>
    </div>
  </div>
  </div>

  <div class="col" id="sched">
  <details class="card">
    <summary><span class="lbl">Openingstijden lab</span> <span class="sum" id="schedSum"></span></summary>
    <div class="row"><span>Rooster</span><button id="schedEn" style="min-width:60px">Aan</button></div>
    <div class="row"><span>Nachtstand</span><input type="range" id="night" min="0" max="120"></div>
    <div class="week" id="week"></div>
    <div class="two"><button id="saveWeek">Opslaan</button></div>
    <div class="two"><button id="showOpen">Opening bekijken</button><button id="showClose">Sluiting bekijken</button></div>
    <p class="hint">Een kwartier voor opening gaan de vakjes één voor één aan, het laatste halfuur loopt een zandloper leeg en elk heel uur komt er een regenboog voorbij.</p>
  </details>
  <details class="card">
    <summary><span class="lbl">Vakanties</span> <span class="sum" id="holNext"></span></summary>
    <div id="hols"></div>
    <div class="two"><button id="holAdd">Toevoegen</button><button id="holSave">Opslaan</button></div>
    <p class="hint">Tijdens een vakantie is het lab dicht en blijft het paneel uit. Einddatum telt mee.</p>
  </details>
  </div>
</main>

<script>
const $ = id => document.getElementById(id);
const PAINT = 8;
const SWATCHES = ['#ff8c28','#ffffff','#ff2a2a','#ffd400','#2aff6a','#00c8ff','#3a4bff','#c43aff','#ff3aa8'];
let textDirty = false;
let S = {mode:0, cols:4, rows:9, modes:[]}, erasing = false, cells = [];

async function post(path, params){
  const body = new URLSearchParams(params);
  try{ const r = await fetch(path, {method:'POST', body}); ok(true);
       if(r.headers.get('content-type')?.includes('json')) apply(await r.json()); }
  catch(e){ ok(false); }
}
function ok(b){ $('dot').style.background = b ? '#3ddc84' : '#e5484d'; }

// throttle: hooguit elke 80 ms een verzoek, laatste waarde wint
function throttle(fn, ms=80){ let t=0, last=null, timer=null;
  return v => { last=v; const now=Date.now();
    if(now-t>=ms){ t=now; fn(last); }
    else if(!timer){ timer=setTimeout(()=>{timer=null; t=Date.now(); fn(last);}, ms-(now-t)); } };
}

function buildGrid(){
  const g = $('grid');
  g.style.gridTemplateColumns = `repeat(${S.cols}, 1fr)`;
  g.style.width = Math.min(100, S.cols * 18) + '%';
  g.innerHTML = ''; cells = [];
  for(let i=0;i<S.cols*S.rows;i++){ const d=document.createElement('div'); d.className='cell'; d.dataset.i=i; g.appendChild(d); cells.push(d); }
}

function buildModes(){
  $('modes').innerHTML = '';
  S.modes.forEach((name,i)=>{ const b=document.createElement('button'); b.textContent=name;
    b.onclick=()=>post('/api/set',{mode:i}); $('modes').appendChild(b); });
}

function apply(s){
  const first = !S.modes.length;
  S = Object.assign(S, s);
  if(first){ buildGrid(); buildModes(); }
  [...$('modes').children].forEach((b,i)=>{ b.classList.toggle('on', i===S.mode);
    if(S.modes[i]==='Kerst') b.style.display = S.xmas ? '' : 'none'; });
  if(document.activeElement!==$('bri')) $('bri').value=S.bri;
  if(document.activeElement!==$('speed')) $('speed').value=S.speed;
  if(document.activeElement!==$('autoMin')) $('autoMin').value=S.autoMin;
  $('autoMinTxt').textContent = S.autoMin + ' min';
  $('color').value = S.color;
  $('auto').textContent = S.auto ? 'Aan' : 'Uit';
  $('auto').classList.toggle('on', S.auto);
  $('statusTxt').textContent = S.status || '';
  $('clock').textContent = S.clock || '';
  $('resume').hidden = !S.override;
  $('schedEn').textContent = S.sched ? 'Aan' : 'Uit';
  $('schedSum').textContent = S.sched ? 'rooster aan' : 'rooster uit';
  $('schedEn').classList.toggle('on', S.sched);
  if(document.activeElement!==$('night')) $('night').value = S.nightBri;
  fillWeek(); fillHols();
  $('textTools').hidden = S.modes[S.mode]!=='Tekst';
  if(document.activeElement!==$('text') && !textDirty) $('text').value = S.text||'';
  $('ts0').classList.toggle('on', !S.textStyle); $('ts1').classList.toggle('on', !!S.textStyle);
  const paint = S.mode===PAINT;
  $('paintTools').hidden = !paint;
  $('hint').textContent = paint ? 'Teken door over de vakjes te vegen' :
    (S.modes[S.mode]==='Test' ? 'Vakjes lichten één voor één op, rij voor rij vanaf linksboven' : 'Tik op een vakje voor een rimpeling');
}

// --- tekenen / tikken op het raster ---
let lastCell = -1;
function tapAt(x,y){
  const el = document.elementFromPoint(x,y);
  if(!el || !el.classList.contains('cell')) return;
  const i = +el.dataset.i;
  if(i===lastCell) return; lastCell = i;
  if(S.mode===PAINT){
    const c = erasing ? '#000000' : $('color').value;
    el.style.backgroundColor = c;
    post('/api/tap',{i, color:c.slice(1)});
  } else post('/api/tap',{i});
}
const grid = $('grid');
grid.addEventListener('pointerdown', e=>{ lastCell=-1; grid.setPointerCapture(e.pointerId); tapAt(e.clientX,e.clientY); });
grid.addEventListener('pointermove', e=>{ if(e.buttons||e.pointerType==='touch') tapAt(e.clientX,e.clientY); });
grid.addEventListener('pointerup', ()=>lastCell=-1);

// --- bediening ---
const sendBri = throttle(v=>post('/api/set',{bri:v}));
const sendSpeed = throttle(v=>post('/api/set',{speed:v}));
const sendColor = throttle(v=>post('/api/set',{color:v.slice(1)}), 120);
$('bri').oninput = e=>sendBri(e.target.value);
$('speed').oninput = e=>sendSpeed(e.target.value);
$('color').oninput = e=>{ erasing=false; $('erase').classList.remove('on'); sendColor(e.target.value); };
$('autoMin').oninput = e=>{ $('autoMinTxt').textContent=e.target.value+' min'; };
$('autoMin').onchange = e=>post('/api/set',{autoMin:e.target.value});
$('auto').onclick = ()=>post('/api/set',{auto: S.auto?0:1});
$('erase').onclick = ()=>{ erasing=!erasing; $('erase').classList.toggle('on',erasing); };
$('fill').onclick = ()=>post('/api/fill',{color:$('color').value.slice(1)});
$('clear').onclick = ()=>post('/api/clear',{});

SWATCHES.forEach(c=>{ const s=document.createElement('i'); s.style.background=c;
  s.onclick=()=>{ $('color').value=c; erasing=false; $('erase').classList.remove('on'); sendColor(c); };
  $('sw').insertBefore(s, $('color')); });

// --- openingstijden ---
const DAYS = [[1,'ma'],[2,'di'],[3,'wo'],[4,'do'],[5,'vr'],[6,'za'],[0,'zo']];  // [tm_wday, naam]
const toHM = m => String(Math.floor(m/60)).padStart(2,'0')+':'+String(m%60).padStart(2,'0');
const toMin = v => { if(!v) return 0; const [h,m]=v.split(':').map(Number); return h*60+m; };
let weekBuilt = false, weekDirty = false;
function buildWeek(){
  const w=$('week'); w.innerHTML='<span></span><b>Blok 1</b><b>Blok 2</b>';
  DAYS.forEach(([d,n])=>{
    w.insertAdjacentHTML('beforeend', `<b>${n}</b>`+[0,1].map(k=>
      `<div class="rng"><input type="time" id="t${d}_${k}_s"><input type="time" id="t${d}_${k}_e"></div>`).join(''));
  });
  w.addEventListener('input', ()=>weekDirty=true);
  weekBuilt = true;
}
function fillWeek(){
  if(!S.week) return;
  if(!weekBuilt) buildWeek();
  if(weekDirty) return;   // niet overschrijven terwijl iemand aan het typen is
  DAYS.forEach(([d])=>[0,1].forEach(k=>{
    const st=S.week[d][k*2], en=S.week[d][k*2+1], on = st<en;
    $(`t${d}_${k}_s`).value = on ? toHM(st) : '';
    $(`t${d}_${k}_e`).value = on ? toHM(en) : '';
  }));
}
$('saveWeek').onclick = ()=>{
  const v=[];
  for(let d=0; d<7; d++) for(let k=0;k<2;k++){ const a=toMin($(`t${d}_${k}_s`).value), b=toMin($(`t${d}_${k}_e`).value); v.push(a<b?a:0, a<b?b:0); }
  weekDirty=false; post('/api/schedule',{w:v.join(',')});
  $('saveWeek').textContent='Opgeslagen ✓'; setTimeout(()=>$('saveWeek').textContent='Opslaan',1500);
};

// --- tekst ---
$('text').oninput = ()=>textDirty=true;
$('textForm').onsubmit = e=>{ e.preventDefault();
  const t=$('text').value.replace(/[\u2665\u2764]\ufe0f?/g,'*').normalize('NFD').replace(/[^\x20-\x7e]/g,'');
  if(!/[a-z0-9!?.+:'\/*-]/i.test(t)) return;
  textDirty=false; $('text').blur(); post('/api/text',{t}); };
$('ts0').onclick = ()=>post('/api/text',{s:0});
$('ts1').onclick = ()=>post('/api/text',{s:1});

// --- vakanties ---
let holDirty = false, holSeen = '';
function holRow(a='',b='',n=''){
  const r=document.createElement('div'); r.className='hol';
  r.innerHTML='<input class="nm" maxlength="23" placeholder="Naam"><input type="date"><input type="date"><button title="Verwijderen">✕</button>';
  const i=r.querySelectorAll('input'); i[0].value=n; i[1].value=a; i[2].value=b;
  i[1].onchange=()=>{ if(!i[2].value || i[2].value<i[1].value) i[2].value=i[1].value; };
  r.querySelector('button').onclick=()=>{ r.remove(); holDirty=true; };
  $('hols').appendChild(r);
}
function fillHols(){
  if(!S.holidays) return;
  const d=new Date(), today=new Date(d-d.getTimezoneOffset()*6e4).toISOString().slice(0,10);
  const nx=[...S.holidays].sort((x,y)=>x[0]<y[0]?-1:1).find(h=>h[1]>=today);
  const nl=x=>new Date(x+'T12:00').toLocaleDateString('nl-NL',{day:'numeric',month:'short'});
  $('holNext').textContent = !nx ? 'geen gepland' : nx[0]<=today ? `nu: ${nx[2]} t/m ${nl(nx[1])}` : `${nx[2]} vanaf ${nl(nx[0])}`;
  const key=JSON.stringify(S.holidays);
  if(holDirty || key===holSeen) return;   // niet overschrijven tijdens het typen
  holSeen=key; $('hols').innerHTML=''; S.holidays.forEach(h=>holRow(...h));
}
$('hols').addEventListener('input', ()=>holDirty=true);
$('holAdd').onclick = ()=>{ holDirty=true; holRow(); };
$('holSave').onclick = ()=>{
  const rows=[...document.querySelectorAll('.hol')].map(r=>[...r.querySelectorAll('input')].map(i=>i.value));
  const bad = rows.some(([n,a,b])=>(n||a||b) && (!a||!b||b<a));
  const list = rows.filter(([n,a,b])=>a&&b);
  const say=t=>{ $('holSave').textContent=t; setTimeout(()=>$('holSave').textContent='Opslaan',2500); };
  if(bad) return say('Datums kloppen niet');
  if(list.length>16) return say('Maximaal 16');
  holDirty=false; holSeen='';
  post('/api/holidays',{h:list.map(([n,a,b])=>[a,b,(n||'Vakantie').replace(/[,;]/g,' ')].join(',')).join(';')});
  say('Opgeslagen ✓');
};
$('schedEn').onclick = ()=>post('/api/schedule',{en:S.sched?0:1});
$('night').onchange = e=>post('/api/schedule',{night:e.target.value});
$('resume').onclick = ()=>post('/api/schedule',{resume:1});
$('showOpen').onclick = ()=>post('/api/show',{type:'open'});
$('showClose').onclick = ()=>post('/api/show',{type:'close'});

// --- live voorbeeld van het paneel ---
async function pollFrame(){
  if(!document.hidden && cells.length){
    try{
      const r = await fetch('/api/frame'); const j = await r.json(); ok(true);
      if(j.mode!==S.mode){ S.mode=j.mode; refreshState(); }
      for(let i=0;i<cells.length;i++){
        const h = '#'+j.f.substr(i*6,6);
        cells[i].style.backgroundColor = h;
        cells[i].style.setProperty('--glow', h==='#000000' ? 'transparent' : h+'99');
      }
    }catch(e){ ok(false); }
  }
  setTimeout(pollFrame, 150);
}
async function refreshState(){
  try{ const r=await fetch('/api/state'); apply(await r.json()); ok(true); }catch(e){ ok(false); }
}
// geef de tijd van dit apparaat door (nodig als de ESP32 geen internet heeft)
post('/api/time',{t: Math.floor(Date.now()/1000)}).then(pollFrame);
setInterval(refreshState, 4000);   // andere telefoons kunnen ook dingen wijzigen
</script>
</body>
</html>
)HTML";
