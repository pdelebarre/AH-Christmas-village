// The setup web page (HTML + JavaScript). Keep this file in the same folder as village.ino.
#pragma once
#include <Arduino.h>

const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Winterdorp setup</title>
<style>
body{margin:0;font:16px/1.4 system-ui,sans-serif;background:#f3efe6;color:#1d2a24}
header{background:#1f4d3a;color:#fff;padding:12px 16px 0}h1{margin:0 0 8px;font-size:21px}
nav{display:flex;gap:4px;overflow-x:auto}nav button{background:none;border:0;color:#cfe0d6;font-weight:600;padding:10px 12px;min-height:44px;border-radius:10px 10px 0 0;width:auto}
nav button[aria-selected=true]{background:#f3efe6;color:#1d2a24}
main{padding:12px;max-width:760px;margin:auto}section[hidden]{display:none}
.card{background:#fff;border:1px solid #d9d2c3;border-radius:12px;padding:10px;margin:8px 0}
.card.bad{border-color:#d63a2f;box-shadow:0 0 0 2px #f6c9c4}
.mv{display:flex;gap:6px}
.f{grid-column:1/-1;display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:8px}
label{font-size:12px;color:#5b6a62;display:block}
input,select,button{font:inherit;width:100%;box-sizing:border-box;min-height:40px;border:1px solid #d9d2c3;border-radius:8px;padding:4px 8px;background:#fff}
input[type=range]{padding:0}button{font-weight:600;cursor:pointer}button.go{background:#1f4d3a;color:#fff;border-color:#1f4d3a}
.hd,.sum{display:grid;grid-template-columns:62px 1fr 64px;gap:8px;align-items:center}
.hd{font-size:12px;font-weight:700;color:#5b6a62;padding:0 11px}
.sum .who{text-align:left;border:0;padding:0;background:none;min-height:44px;display:block;overflow-wrap:anywhere}
.sum .who small{display:block;font-weight:400;color:#8a4b0a}.sum .who i{font-style:normal;font-weight:400;font-size:12px;color:#5b6a62}
.led{background:#1f4d3a;color:#fff;border-radius:8px;text-align:center;font-weight:700;font-size:20px;line-height:1.1;padding:5px 0}.led small{display:block;font-size:10px;font-weight:600}
.led.no{background:#b9b2a3}.bad .led{background:#b3261e}.ed{border-top:1px solid #eee;margin-top:8px;padding-top:8px}.ed .mv{flex-direction:row}.ed .mv button{width:auto;flex:1;min-height:40px}
.miss{color:#b3261e;font-size:13px}
.row{display:grid;grid-template-columns:1fr auto auto auto;gap:6px;align-items:center;padding:6px 0;border-bottom:1px solid #eee}
.row button{width:auto;min-height:38px;padding:0 12px}.row small{color:#5b6a62}
.meter{height:10px;background:#e7e2d6;border-radius:6px;overflow:hidden;margin:6px 0}.meter b{display:block;height:100%;background:#d9822b}
.bar{position:sticky;bottom:0;background:#f3efe6;padding:10px 0;display:flex;flex-wrap:wrap;gap:8px}.bar button{flex:1}
#msg{width:100%;font-weight:600}#msg:empty{display:none}
</style></head><body>
<header><h1>Winterdorp setup</h1><nav role="tablist">
<button role="tab" data-t="items" aria-selected="true">Mapping</button><button role="tab" data-t="sounds">Sounds</button>
<button role="tab" data-t="con">Concert</button><button role="tab" data-t="orch">Orchestra</button><button role="tab" data-t="set">Settings</button></nav></header>
<main>
<section id="items"><div class="card" id="stat">Checking the card…</div><button id="bp" style="margin-bottom:8px">Beep: test the speaker without the card</button><p>One line = one object, with its LED and its sound. They light up from top to bottom. <b>Tap a line to change it.</b> Test lights that LED and plays its sound.</p><button class="go" id="chk">Check all lamps and sounds</button><div class="card" id="rep" hidden></div><div class="hd"><span>LED</span><span>Object and sound</span><span></span></div><div id="list">Loading…</div></section>
<section id="sounds" hidden><div class="card"><b>Sound library</b> <small id="space"></small>
<label for="up">Add MP3 files (short effects, a few seconds each)</label><input id="up" type="file" accept=".mp3,audio/mpeg" multiple>
<div id="prog"></div></div><div class="card" id="flist"></div></section>
<section id="con" hidden><p>Press the button until you see 4 flashes: the medley plays, then these carols. Press twice quickly for the next one. In light + sound, every round ends with another one.</p><div class="card"><label for="cup">Add your own Christmas MP3s (up to 8 MB, 128 kbps is best)</label><input id="cup" type="file" accept=".mp3,audio/mpeg" multiple></div><div class="card" id="clist"></div></section>
<section id="orch" hidden><p>The finale plays when all objects are lit, and in the concert mode (4 flashes). Tracks 1 to 20 only play if Jingle Bells is on in Settings. Replace any track with your own MP3.</p><div class="card" id="olist"></div><input id="oup" type="file" accept=".mp3,audio/mpeg" hidden></section>
<section id="set" hidden><div class="card f"><div><label>Volume (0–30)</label><input id="vol" type="number" min="0" max="30"></div>
<div><label>Jingle Bells between the objects (seconds, 0 = off)</label><input id="orchs" type="number" min="0" max="32"></div>
<div><label>Hold all lit (seconds)</label><input id="hold" type="number" min="0" max="3600"></div>
<div><label>Lights flicker with the sound</label><select id="fol"><option value="0">Off</option><option value="1">Effects only</option><option value="2">Effects + music</option></select></div></div>
<button id="reset">Load the default item list</button></section>
<div class="bar"><div id="msg"></div><button class="go" id="save">Save and close</button><button id="stop">Stop sound</button><button id="quit">Close, don't save</button></div>
</main>
<script>
const FX=['Steady','Candle','Breathe','Twinkle','Blink'];let I=[],F=[],O=[],C=[],E=-1;
const $=id=>document.getElementById(id),esc=s=>String(s).replace(/&/g,'&amp;').replace(/"/g,'&quot;').replace(/</g,'&lt;');
const say=m=>$('msg').textContent=m,kb=n=>n<1048576?Math.round(n/1024)+' KB':n<1073741824?(n/1048576).toFixed(1)+' MB':(n/1073741824).toFixed(1)+' GB';
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>{document.querySelectorAll('nav button').forEach(x=>x.setAttribute('aria-selected',x===b));document.querySelectorAll('main section').forEach(s=>s.hidden=s.id!==b.dataset.t)});
function opts(n,sel){let s=`<option value="255"${sel==255?' selected':''}>none</option>`;for(let k=0;k<n;k++)s+=`<option value="${k}"${k==sel?' selected':''}>OUT ${k}${k!=sel&&I.some(t=>t.led==k)?' · '+esc(I.find(t=>t.led==k).name):''}</option>`;return s}
function sopts(sel){let s=`<option value="-"${sel=='-'?' selected':''}>no sound</option>`;const names=F.map(f=>f.n);if(sel!='-'&&!names.includes(sel))s+=`<option value="${esc(sel)}" selected>${esc(sel)} (missing)</option>`;names.forEach(n=>s+=`<option value="${esc(n)}"${n==sel?' selected':''}>${esc(n)}</option>`);return s}
function draw(){const used={};I.forEach(t=>{if(t.led!=255)used[t.led]=(used[t.led]||0)+1});const names=F.map(f=>f.n);
 const free=[...Array(24).keys()].filter(k=>!used[k]);
 $('list').innerHTML=I.map((t,i)=>{const dup=t.led!=255&&used[t.led]>1,no=t.snd=='-',ms=!no&&!names.includes(t.snd);return`<div class="card${dup?' bad':''}"><div class="sum">
 <span class="led${t.led==255?' no':''}"><small>${t.led==255?'NO LED':'OUT'}</small>${t.led==255?'–':t.led}</span>
 <button class="who" aria-expanded="${E==i}" onclick="E=E==${i}?-1:${i};draw()">${esc(t.name)} <i>${E==i?'▲':'▼'}</i><small>${no?'no sound':'♪ '+esc(t.snd)}${ms?' <span class=miss>missing</span>':''}</small>${dup?'<span class=miss>OUT '+t.led+' is used twice</span>':''}</button>
 <button onclick="test(${i})">Test</button></div>${E!=i?'':`<div class="f ed"><div><label>Object name</label><input value="${esc(t.name)}" onchange="I[${i}].name=this.value;draw()"></div>
 <div><label>LED output</label><select onchange="I[${i}].led=+this.value;draw()">${opts(24,t.led)}</select></div>
 <div><label>Sound</label><select onchange="I[${i}].snd=this.value;draw()">${sopts(t.snd)}</select></div>
 <div><label>Light effect</label><select onchange="I[${i}].fx=+this.value">${FX.map((f,k)=>`<option value="${k}"${k==t.fx?' selected':''}>${f}</option>`).join('')}</select></div>
 <div><label>Brightness ${t.bri}%</label><input type="range" min="5" max="100" value="${t.bri}" onchange="I[${i}].bri=+this.value;draw()"></div>
 <div><label>Order: number ${i+1} to light up</label><span class="mv"><button onclick="mv(${i},-1)">▲ Earlier</button><button onclick="mv(${i},1)">▼ Later</button></span></div></div>`}</div>`}).join('')+`<p>Free LED outputs: ${free.length?free.map(k=>'OUT '+k).join(', '):'none'}</p>`;
 $('flist').innerHTML=F.length?F.map(f=>{const n=I.filter(t=>t.snd==f.n).length;return`<div class="row"><span>${esc(f.n)}<br><small>${kb(f.s)}${n?' · used by '+n+' item'+(n>1?'s':''):''}</small></span><button onclick="play('sounds','${esc(f.n)}')">▶</button><button onclick="del('${esc(f.n)}')">Delete</button><span></span></div>`}).join(''):'No sounds yet.';
 $('clist').innerHTML=C.length?C.map(f=>`<div class="row"><span>${esc(f.n.replace(/\.mp3$/i,'').replace(/_/g,' '))}<br><small>${kb(f.s)}</small></span><button aria-label="Play ${esc(f.n)}" onclick="play('concert','${esc(f.n)}')">▶</button><button onclick="delc('${esc(f.n)}')">Delete</button><span></span></div>`).join(''):'No carols yet. Copy the folder "concert" to the SD card.';
 const slots=[...Array(20)].map((_,k)=>String(k+1).padStart(2,'0')+'.mp3').concat(['finale.mp3']);
 $('olist').innerHTML=slots.map(n=>{const f=O.find(o=>o.n==n);return`<div class="row"><span>${n=='finale.mp3'?'Finale':'Track '+(+n.slice(0,2))}<br><small>${f?kb(f.s):'<span class=miss>missing</span>'}</small></span><button ${f?'':'disabled'} aria-label="Play ${n}" onclick="play('orch','${n}')">▶</button><button onclick="pick('${n}')">${f?'Replace':'Upload'}</button><span></span></div>`}).join('')}
let run=0;const wait=ms=>new Promise(r=>setTimeout(r,ms));
async function one(dir,n,led,ms){const me=run;if(led>=0&&led<24)await post(`/api/test?led=${led}`);if(!n||n=='-'){await wait(ms);return'no sound chosen'}
 if(!await post(`/api/play?dir=${dir}&name=${encodeURIComponent(n)}&vol=${+$('vol').value}`))return'file missing or not readable';
 await wait(ms);if(me!=run)return'';const h=await(await fetch('/api/heard')).json();return h.n<2000?'file found, but it does not play':h.peak<500?'plays, but it is silent':''}
function fin(m){run=0;$('chk').textContent='Check all lamps and sounds';post('/api/stop');if(m)say(m)}
$('chk').onclick=async()=>{if(run){fin('Check stopped.');return}const me=run=Date.now(),bad=[];$('chk').textContent='Stop the check';$('rep').hidden=true;
 try{for(let i=0;i<I.length;i++){say(`${i+1} of ${I.length}: ${I[i].name} (OUT ${I[i].led==255?'none':I[i].led}). Is this lamp on, and do you hear it?`);const e=await one('sounds',I[i].snd,I[i].led,4500);if(run!=me)return;if(e)bad.push(I[i].name+': '+e)}
 for(let k=1;k<22;k++){const n=k>20?'finale.mp3':String(k).padStart(2,'0')+'.mp3';say(`Orchestra ${k} of 21: ${n}`);const e=await one('orch',n,-1,1500);if(run!=me)return;if(e)bad.push('Orchestra '+n+': '+e)}
 $('rep').hidden=false;$('rep').innerHTML=bad.length?'<b>Problems found</b><br>'+bad.map(esc).join('<br>'):'<b>All sound files were read and played.</b> Did you see and hear them all? Then everything is right.';fin('Check finished.')}
 catch(e){if(run==me){fin();say('No answer from the village. Check that your phone is still on Winterdorp.')}}};
let slot='';function pick(n){slot=n;$('oup').click()}
function mv(i,d){const j=i+d;if(j<0||j>=I.length)return;[I[i],I[j]]=[I[j],I[i]];E=j;draw()}
function parse(t){const L=t.trim().split('\n'),h=L.shift().split(' ');$('vol').value=h[1];$('orchs').value=h[2];$('hold').value=h[3];$('fol').value=h[4]||2;
 I=L.map(l=>{const p=l.split(' ');return{led:+p[0],fx:+p[1],bri:+p[2],snd:p[3],name:p.slice(4).join(' ')}})}
function text(){return`V4 ${+$('vol').value} ${+$('orchs').value} ${+$('hold').value} ${$('fol').value}\n`+I.map(t=>`${t.led} ${t.fx} ${t.bri} ${t.snd||'-'} ${t.name.replace(/[\r\n]/g,' ').trim()||'item'}`).join('\n')+'\n'}
async function files(){const a=await(await fetch('/api/files?dir=sounds')).json(),b=await(await fetch('/api/files?dir=orch')).json(),c=await(await fetch('/api/files?dir=concert')).json();
 F=a.files.sort((x,y)=>x.n<y.n?-1:1);O=b.files;C=c.files.sort((x,y)=>x.n<y.n?-1:1);
 if(!a.sd){say('No microSD card found: insert one and restart.');return}
 $('space').textContent=`· ${F.length} files, ${kb(F.reduce((t,f)=>t+f.s,0))}`}
async function stat(){const t=await(await fetch('/api/status')).json(),L=[],no=O.filter(o=>/^(\d\d|finale)\.mp3$/i.test(o.n)).length;
 if(!t.sd)L.push('<b class=miss>The SD card cannot be read.</b> No sound is possible. Unplug the USB, push the card in until it clicks and try again. Formatted as FAT32?');
 else{L.push(`<b>SD card OK.</b> ${F.length} sounds, ${no} of 21 orchestra files, ${C.length} carols.`);if(!F.length)L.push('<span class=miss>The folder "sounds" is empty or missing.</span>');if(no<21)L.push('<span class=miss>The folder "orch" is missing or not complete.</span>')}
 if(t.crash)L.push('<b class=miss>The D1 mini restarted by itself.</b> Send this text to Claude: '+esc(t.crash)+' (free memory '+t.heap+')');
 $('stat').innerHTML=L.join('<br>')}
$('bp').onclick=()=>{post('/api/beep');say('You should hear a short beep. No beep? Then check the amplifier, the speaker and their wires.')};
async function refresh(){await files();draw()}
async function post(u){const r=await fetch(u,{method:'POST'});return r.ok}
function test(i){const t=I[i];post(`/api/test?led=${t.led}`);if(t.snd&&t.snd!='-')play('sounds',t.snd);say('Testing '+t.name)}
function play(dir,n){post(`/api/play?dir=${dir}&name=${encodeURIComponent(n)}&vol=${+$('vol').value}`);say('Playing '+n)}
async function del(n){const u=I.filter(t=>t.snd==n).length;if(!confirm(`Delete ${n}?`+(u?` ${u} item(s) use it and will have no sound.`:'')))return;
 await post(`/api/delete?dir=sounds&name=${encodeURIComponent(n)}`);I.forEach(t=>{if(t.snd==n)t.snd='-'});refresh();say(`${n} deleted. Save to keep the item changes.`)}
async function delc(n){if(!confirm(`Delete ${n}?`))return;await post(`/api/delete?dir=concert&name=${encodeURIComponent(n)}`);await refresh();say(n+' deleted.')}
function upload(file,dir,name){return new Promise(res=>{if(!file)return res();const fd=new FormData();fd.append('f',file,file.name);
 const x=new XMLHttpRequest();x.open('POST',`/api/upload?dir=${dir}`+(name?`&name=${name}`:''));
 x.upload.onprogress=e=>say(`Uploading ${file.name}: ${Math.round(100*e.loaded/e.total)}%`);
 x.onload=()=>{say(x.status==200?`${file.name} saved`:`${file.name}: ${x.responseText||'upload failed'}`);res()};x.onerror=()=>{say('Upload failed');res()};x.send(fd)})}
$('up').onchange=async e=>{for(const f of e.target.files){if(f.size>4194304){say(`${f.name} is over 4 MB: skipped`);continue}await upload(f,'sounds')}e.target.value='';refresh()};
$('cup').onchange=async e=>{for(const f of e.target.files){if(f.size>8388608){say(`${f.name} is over 8 MB: skipped`);continue}await upload(f,'concert')}e.target.value='';refresh()};
$('save').onclick=async()=>{const r=await fetch('/api/config',{method:'POST',body:text()});const m=await r.text();say(r.ok?'Saved on the card. The Wi-Fi switches off and the show restarts.':'Not saved: '+m)};
$('oup').onchange=async e=>{const f=e.target.files[0];e.target.value='';if(f){if(f.size>4194304)say(`${f.name} is over 4 MB`);else{await upload(f,'orch',slot);refresh()}}};
$('stop').onclick=()=>post('/api/stop');
$('reset').onclick=async()=>{parse(await(await fetch('/api/defaults')).text());E=-1;draw();say('Default list loaded: press Save to keep it.')};
$('quit').onclick=async()=>{await post('/api/quit');say('Closed without saving. The Wi-Fi is now off.')};
(async()=>{try{parse(await(await fetch('/api/config')).text());await refresh();await stat()}catch(e){say('Could not read the settings.')}})();
</script></body></html>)HTML";
