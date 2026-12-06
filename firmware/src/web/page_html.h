// The single-page web UI, served at /. Mode buttons are built at runtime
// from /api/modes, so adding a mode needs no HTML change. The live preview
// is web-preview/diffuser.js, minified into the page script (inline-into-page.py).
#pragma once
#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>rgb-pixel-panel</title>
<style>
:root{color-scheme:dark}
body{margin:0 auto;max-width:480px;padding:16px;font:16px system-ui,sans-serif;background:#10141a;color:#e8edf2}
h1{font-size:1.25rem;margin:0 0 12px}
.card{background:#1a212b;border-radius:14px;padding:14px;margin-bottom:14px}
h2{font-size:.75rem;text-transform:uppercase;letter-spacing:.08em;color:#8fa0b3;margin:0 0 10px}
.pvsw{float:right;text-transform:none;letter-spacing:0;font-weight:400;font-size:.72rem}
.pvsw button{padding:3px 8px;border:0;border-radius:7px;background:#2a3544;color:inherit;font:inherit;cursor:pointer}
.pvsw button.on{background:#1f8f5f;font-weight:600}
.h3{font-size:.7rem;text-transform:uppercase;letter-spacing:.06em;color:#6a7a8c;margin:12px 0 6px}
.h3:first-child{margin-top:0}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.m{padding:12px 8px;border:0;border-radius:10px;background:#2a3544;color:inherit;font-size:.95rem}
.m.on{background:#1f8f5f;font-weight:600}
.sw{display:flex;flex-wrap:wrap;gap:10px;align-items:center}
.sw button.c{width:40px;height:40px;border-radius:50%;border:3px solid #10141a;padding:0}
.sw button.c.sel{border-color:#fff}
input[type=color]{width:46px;height:40px;border:0;background:none;padding:0}
input[type=range]{width:100%}
label{display:flex;align-items:center;gap:6px;font-size:.95rem}
select{background:#10141a;color:inherit;border:1px solid #2a3544;border-radius:8px;padding:6px}
input[type=number]{width:90px;padding:8px 10px;border-radius:10px;border:1px solid #2a3544;background:#10141a;color:inherit;font:inherit}
input[type=text]{width:100%;box-sizing:border-box;padding:10px 12px;border-radius:10px;border:1px solid #2a3544;background:#10141a;color:inherit;font:inherit}
.small{font-size:.85rem;color:#8fa0b3;margin-top:8px}
#pv{display:block;width:100%;max-width:280px;margin:0 auto;aspect-ratio:1;background:#05070a;border-radius:12px}
.link{background:none;border:0;color:#6cc;padding:4px 0;font-size:.9rem}
progress{width:100%;height:10px;margin-top:8px}
textarea{width:100%;box-sizing:border-box;margin-top:8px;padding:8px 10px;border-radius:10px;border:1px solid #2a3544;background:#10141a;color:inherit;font:12px ui-monospace,monospace;white-space:pre;overflow:auto}
details summary{cursor:pointer;color:#6cc;margin-top:10px;font-size:.9rem}
</style></head><body>
<h1>rgb-pixel-panel</h1>
<div class="card"><h2>Live preview <span id="pvm"></span>
<span class="pvsw"><button type="button" id="pvdiff">Diffuser</button><button type="button" id="pvraw">Raw LEDs</button></span></h2>
<canvas id="pv" width="280" height="280"></canvas>
<div class="small">As it looks through the printed diffuser, at the current brightness. Updates ~6x/s while this tab is visible.</div></div>
<div class="card"><h2>Show (for recording)</h2>
<div class="grid"><button class="m" id="sh1">Start social</button><button class="m" id="sh2">Start full</button></div>
<button class="m" id="shx" style="width:100%;margin-top:8px">Stop</button>
<progress id="shp" max="1" value="0"></progress>
<div class="small" id="shs">Idle</div>
<div class="small">A scripted, repeatable take that starts with 2 s of dark so you can hit record, then plays the same frames every time and ends dark. <b>social</b> is ~60 s, <b>full</b> ~3 min. The <b>BOOT</b> button starts the last-used script (or restarts it); hold it for 1 s to stop. Remote frames and commands are ignored while it runs.</div>
<details id="shd"><summary>Edit scripts</summary>
<label style="margin-top:8px">Script <select id="shn"><option>social</option><option>full</option></select> <span class="small" id="shc" style="margin:0"></span></label>
<textarea id="sht" rows="14" spellcheck="false" autocapitalize="off" autocomplete="off"></textarea>
<div class="grid" style="margin-top:8px"><button class="m" id="shsave">Save</button><button class="m" id="shreset">Reset to built-in</button></div>
<div class="small" id="she">Steps: {"m":mode,"ms":length, optional text, speed, colors, until, hold, turbo, preset, seed, label}. Change the "text" of the text steps to say something else. Saved scripts apply the next time a show starts.</div></details></div>
<div class="card"><h2>Mode</h2><div id="modes" class="small">Loading modes...</div></div>
<div class="card"><h2>Demo</h2>
<div class="grid"><button class="m" data-m="demo">Demo</button>
<label>Seconds each <input type="number" id="dsec" min="5" max="300" step="5" value="30"></label></div>
<div class="small" id="dnow">Cycles through the effects, games and simulations (shuffled). Games that end early move on after a short pause. 5-300 seconds per mode, remembered.</div></div>
<div class="card"><h2>Colors</h2>
<div class="sw" id="sw"></div>
<div class="sw" style="margin-top:10px"><input type="color" id="pick" value="#00ffff"><span class="small" style="margin:0">custom color</span>
<button class="link" id="clr" style="margin-left:auto">Clear selection</button></div>
<div class="small">Tap swatches to select several (max 8). Solid shows them as stripes, Sparkle uses them as a palette, Text uses the first color. None selected: white / random.</div></div>
<div class="card"><h2>Scrolling text</h2>
<input type="text" id="txt" maxlength="64" placeholder="Type a message" autocomplete="off" enterkeyhint="done">
<div class="small">ASCII, max 64 characters. Press Enter or leave the box to show it. State is remembered across reboots.</div></div>
<div class="card"><h2>Brightness <span id="bv"></span></h2>
<input type="range" id="br" min="0" max="255" value="20">
<div class="small" id="cap"></div></div>
<div class="card"><h2>Panel layout</h2>
<div class="sw"><label><input type="checkbox" id="lserp"> Serpentine</label>
<label><input type="checkbox" id="lflip"> Flip X</label>
<label><input type="checkbox" id="lcol"> Column-major</label>
<label>Rotate <select id="lrot"><option>0</option><option>90</option><option>180</option><option>270</option></select></label></div>
<div class="small">Press <b>Calibrate</b> (under Tools above). Correct = <b>red</b> dot top-left, <b>green</b> top-right, <b>blue</b> bottom-left, white arrow pointing <b>up</b>. If rows look reversed on alternate lines, toggle Serpentine. If left/right are swapped, toggle Flip X. If the arrow points sideways or the colors sit in the wrong corners, try Rotate and Column-major. Saved automatically.</div></div>
<div class="card"><h2>Remote backend</h2>
<input type="text" id="rurl" maxlength="128" placeholder="ws://192.168.1.50:8787/v1/device" autocomplete="off" spellcheck="false">
<div class="sw" style="margin-top:10px"><label><input type="checkbox" id="ren"> Connect to backend</label><button class="link" id="rsave" style="margin-left:auto">Save URL</button></div>
<div class="small" id="rst">...</div>
<button class="m" id="rrel" style="display:none;width:100%;margin-top:10px">Release local control</button>
<div class="small">The board connects out to the backend (it is never exposed itself). While a backend session is live it manages the panel: mode, color and text changes here are refused until you press <b>Release local control</b> (lasts until the next reconnect). Layout and brightness always work. If the backend is gone for 20 s the panel shows its idle mode.</div></div>
<div class="card"><h2>Status</h2><div id="st" class="small" style="margin:0">...</div></div>
<script>
!function(t){var r=.035,i="matrixPreviewView",a="diffuser",e="#0b0d10",n=[.82,.805,.79],h=[.7,.685,.67],o=[.62,.605,.59];try{var l=t.localStorage&&t.localStorage.getItem(i);"raw"!==l&&"diffuser"!==l||(a=l)}catch(t){}function f(t,r,i){return t<r?r:t>i?i:t}function u(t,r,i){function a(t){var r,i=t/255*16;return(r=f(r=i/(1+.08*i),0,1))<=.0031308?12.92*r:1.055*Math.pow(r,1/2.4)-.055}r*=1,i*=.94;var e=a(t*=.98),n=a(r),h=a(i),o=.2126*e+.7152*n+.0722*h,l=1.12;return[f(o+(e-o)*l,0,1),f(o+(n-o)*l,0,1),f(o+(h-o)*l,0,1)]}function c(t,r){var i=Math.round(255*f(t[0],0,1)),a=Math.round(255*f(t[1],0,1)),e=Math.round(255*f(t[2],0,1));return null==r?"rgb("+i+","+a+","+e+")":"rgba("+i+","+a+","+e+","+r+")"}function s(t,r,i){return[t[0]+(r[0]-t[0])*i,t[1]+(r[1]-t[1])*i,t[2]+(r[2]-t[2])*i]}function v(t,r,i,a,e,n){n=Math.min(n,a/2,e/2),t.beginPath(),t.roundRect?t.roundRect(r,i,a,e,n):(t.moveTo(r+n,i),t.arcTo(r+a,i,r+a,i+e,n),t.arcTo(r+a,i+e,r,i+e,n),t.arcTo(r,i+e,r,i,n),t.arcTo(r,i,r+a,i,n),t.closePath())}function w(r){var i=1;try{i=Math.max(1,t.devicePixelRatio||1)}catch(t){}var a=r.getBoundingClientRect(),e=a.width||r.clientWidth||r.width||280,n=a.height||r.clientHeight||r.height||280,h=Math.max(1,Math.round(e*i)),o=Math.max(1,Math.round(n*i));return r.width===h&&r.height===o||(r.width=h,r.height=o),i}function d(t,r,i,a,e){if("raw"===e){var n=Math.min(t/i,r/a);return{x:(t-i*n)/2,y:(r-a*n)/2,pitch:n,seam:0,px:0,py:0,pw:t,ph:r,raw:!0}}var h=10*i+10+.4,o=.02*Math.min(t,r),l=Math.min((t-2*o)/h,(r-2*o)/(10*a+10+.4)),f=h*l,u=(10*a+10+.4)*l,c=(t-f)/2,s=(r-u)/2,v=10*l,w=5*l;return{x:c+w,y:s+w,pitch:v,seam:Math.max(1,.04*v),px:c,py:s,pw:f,ph:u,raw:!1}}function p(t,r,i,a){for(var e=function(t,r){for(var i=t.length,a=new Float32Array(i),e=f(r,0,255)/255,n=0,h=0;h<i;h++)a[h]=t[h]*e,n+=a[h];var o=20*n/255;if(o>400&&o>0)for(var l=400/o,u=0;u<i;u++)a[u]*=l;return a}(t,r),n=i*a,h=new Array(n),o=0;o<n;o++){var l=e[3*o],c=e[3*o+1],s=e[3*o+2];h[o]=l+c+s<.5?null:u(l,c,s)}return h}t.Diffuser={draw:function(t,i,l){l=l||{},w(t);var f=function(t){var r=0|t.w,i=0|t.h,a=r*i,e=new Uint8Array(3*a);if(t.rgb)for(var n=t.rgb,h=0,o=Math.min(n.length,e.length);h<o;h++)e[h]=n[h];else if(t.hex)for(var l=t.hex,f=0,u=0;f<a;f++,u+=6)e[3*f]=parseInt(l.substr(u,2),16)||0,e[3*f+1]=parseInt(l.substr(u+2,2),16)||0,e[3*f+2]=parseInt(l.substr(u+4,2),16)||0;return{w:r,h:i,rgb:e}}(i||{});if(f.w&&f.h){var u=null==l.brightness?20:+l.brightness,g=l.view||a,y=t.getContext("2d"),x=d(t.width,t.height,f.w,f.h,g),m=p(f.rgb,u,f.w,f.h);"raw"===g?function(t,r,i,a,n){t.fillStyle=e,t.fillRect(0,0,t.canvas.width,t.canvas.height);for(var h=.42*r.pitch,o=0;o<n;o++)for(var l=0;l<a;l++){var f=i[o*a+l];t.fillStyle=f?c(f):"#161b22",t.beginPath(),t.arc(r.x+(l+.5)*r.pitch,r.y+(o+.5)*r.pitch,h,0,7),t.fill()}}(y,x,m,f.w,f.h):function(t,i,a,l,f){var u=i.pitch,w=i.seam,d=u-w,p=.1*d,g=function(t){for(var r=[0,0,0],i=0,a=0;a<t.length;a++)t[a]&&(r[0]+=t[a][0],r[1]+=t[a][1],r[2]+=t[a][2],i++);return i?[r[0]/i,r[1]/i,r[2]/i,i]:null}(a),y=0,x=n;g&&(y=Math.min(.1,.02+g[3]/(l*f)*.14),x=s(n,[g[0],g[1],g[2]],y));var m=s(h,x,.35);function M(t,r,a){var e=a||0;return{x:i.x+t*u+w/2-e,y:i.y+r*u+w/2-e,s:d+2*e}}t.fillStyle=e,t.fillRect(0,0,t.canvas.width,t.canvas.height),t.fillStyle=c(x),v(t,i.px,i.py,i.pw,i.ph,Math.min(i.pw,i.ph)*r),t.fill(),t.save(),v(t,i.px,i.py,i.pw,i.ph,Math.min(i.pw,i.ph)*r),t.clip(),t.strokeStyle=c(s(x,o,.55),.55),t.lineWidth=Math.max(1.5,.04*u),v(t,i.px+.5,i.py+.5,i.pw-1,i.ph-1,Math.min(i.pw,i.ph)*r),t.stroke(),t.restore();for(var b=0;b<f;b++)for(var S=0;S<l;S++){var T=a[b*l+S];if(T){var R=.2126*T[0]+.7152*T[1]+.0722*T[2],k=M(S,b,.2*u),C=M(S,b,.48*u);t.fillStyle=c(T,.38*R),v(t,k.x,k.y,k.s,k.s,.2*k.s),t.fill(),t.fillStyle=c(T,.12*R),v(t,C.x,C.y,C.s,C.s,.32*C.s),t.fill()}}t.strokeStyle=c(m,.32),t.lineWidth=Math.max(1,.28*w),t.beginPath();for(var P=0;P<=l;P++){var I=i.x+P*u;t.moveTo(I,i.y),t.lineTo(I,i.y+f*u)}for(var A=0;A<=f;A++){var W=i.y+A*u;t.moveTo(i.x,W),t.lineTo(i.x+l*u,W)}t.stroke();for(var _=0;_<f;_++)for(var B=0;B<l;B++){var V=a[_*l+B];if(V){var z=.2126*V[0]+.7152*V[1]+.0722*V[2],D=M(B,_,0),F=D.x+D.s/2,G=D.y+D.s/2,H=t.createRadialGradient(F,G,.06*D.s,F,G,.55*D.s),U=s([Math.min(1,1.1*V[0]),Math.min(1,1.1*V[1]),Math.min(1,1.1*V[2])],[1,1,1],.04+.18*z);H.addColorStop(0,c(U)),H.addColorStop(.28,c(V)),H.addColorStop(1,c(V)),t.save(),v(t,D.x,D.y,D.s,D.s,p),t.clip(),t.fillStyle=H,t.fillRect(D.x,D.y,D.s,D.s),t.restore()}}}(y,x,m,f.w,f.h),t._diffuser={w:f.w,h:f.h,kind:g}}},hit:function(t,r,i,e,n){if(n|=0,!(e|=0)||!n)return null;var h=t.getBoundingClientRect();if(!h.width||!h.height)return null;var o=t._diffuser&&t._diffuser.kind||a,l=d(t.width,t.height,e,n,o),f=(r-h.left)/h.width*t.width,u=(i-h.top)/h.height*t.height,c=Math.floor((f-l.x)/l.pitch),s=Math.floor((u-l.y)/l.pitch);return c<0||s<0||c>=e||s>=n?null:{x:c,y:s}},resize:w,setView:function(r){a="raw"===r?"raw":"diffuser";try{t.localStorage&&t.localStorage.setItem(i,a)}catch(t){}return a},view:function(){return a},layout:d}}("undefined"!=typeof window?window:globalThis);
const SW=['ff0000','ff5a00','ffb400','00ff00','00ffff','0000ff','a000ff','ff2080','ffffff'];
const $=i=>document.getElementById(i);
const esc=s=>String(s==null?'':s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
let st={mode:'',colors:[],brightness:20,maxBrightness:80,text:'',serpentine:0,rotate:0,flipx:0,colmajor:0,demoSeconds:30,demoMode:'',demoLabel:'',timeSynced:false},busy=0,sentTime=0;
// Mode buttons come from /api/modes (the firmware's mode registry). Demo has its own card.
const loadModes=async()=>{try{const r=await fetch('/api/modes',{cache:'no-store'});const j=await r.json();
$('modes').classList.remove('small');
$('modes').innerHTML=j.groups.filter(g=>g.name!=='Demo').map(g=>'<div class="h3">'+esc(g.name)+'</div><div class="grid">'+g.modes.filter(m=>m.key!=='remote'&&m.key!=='show').map(m=>'<button class="m" data-m="'+esc(m.key)+'">'+esc(m.label)+'</button>').join('')+'</div>').join('');draw()}catch(e){setTimeout(loadModes,2000)}};
$('sw').innerHTML=SW.map(c=>'<button class="c" data-c="'+c+'" style="background:#'+c+'"></button>').join('');
const call=async p=>{busy++;try{const r=await fetch(p,{cache:'no-store'});const j=await r.json();if(r.ok){st=j;draw()}else{$('st').textContent=(j.error||'error')+(j.managed?' (press Release local control in the Remote card)':'');if(r.status===409)setTimeout(()=>call('/api/state'),1500)}}catch(e){$('st').textContent='Disconnected...'}busy--};
const set=q=>call('/api/set?'+q);
const draw=()=>{
if(lastFrame)Diffuser.draw(pv,lastFrame,{brightness:st.brightness});
document.querySelectorAll('.m').forEach(b=>b.classList.toggle('on',b.dataset.m===st.mode));
document.querySelectorAll('.c').forEach(b=>b.classList.toggle('sel',st.colors.indexOf(b.dataset.c)>=0));
if(st.colors.length)$('pick').value='#'+st.colors[0];
if(document.activeElement!==$('br'))$('br').value=st.brightness;
$('bv').textContent=$('br').value;
$('cap').textContent='Firmware caps brightness at '+st.maxBrightness+' (power limit).';
if(document.activeElement!==$('txt'))$('txt').value=st.text||'';
if(document.activeElement!==$('dsec'))$('dsec').value=st.demoSeconds;
$('dnow').textContent=st.mode==='demo'?('Now playing: '+(st.demoLabel||'...')+' ('+st.demoSeconds+' s each)'):('Cycles through the effects, games and simulations (shuffled). Games that end early move on after a short pause. 5-300 seconds per mode, remembered.');
if(st.net==='ap'&&st.timeSynced===false&&!sentTime){sentTime=1;set('time='+Math.floor(Date.now()/1000))}
sh();
const R=st.remote||{};
if(document.activeElement!==$('rurl'))$('rurl').value=R.url||'';$('ren').checked=R.status!=='off'&&R.status!=='disabled';
$('rst').innerHTML='Link: <b>'+esc(R.status||'?')+'</b>'+(R.killed?' &middot; <b>KILLED</b> (dark until the backend resumes)':'')+(R.managed?' &middot; managed by backend':R.released?' &middot; released to local':'')+(R.error?' ('+esc(R.error)+')':'')+'<br>Device id: '+esc(R.deviceId||'?')+' &middot; last seq '+esc(R.lastSeq||0)+' &middot; drops '+esc(R.drops||0)+' &middot; idle '+esc(R.idle||'?');
const D=R.diag;if(D)$('rst').innerHTML+='<br>Diag: connects '+D.connects+' (failed '+D.connectFails+') &middot; disconnects '+D.disconnects+' &middot; hello '+D.helloSent+'/ack '+D.helloAcks+(D.lastDisconnect?' &middot; last disconnect: '+esc(D.lastDisconnect)+' ('+D.lastDisconnectAgoS+' s ago)':'')+(D.lastCloseCause?' &middot; we closed: '+esc(D.lastCloseCause)+' ('+D.lastCloseAgoS+' s ago)':'')+(D.protoMismatch?' &middot; proto mismatch '+D.protoMismatch+' (got '+esc(D.serverProto)+')':'')+(D.silenceCloses?' &middot; silence closes '+D.silenceCloses:'')+(D.nacksSent?' &middot; nacks '+D.nacksSent:'')+(D.jsonErrors?' &middot; json errors '+D.jsonErrors:'')+(D.wsErrors?' &middot; ws errors '+D.wsErrors:'')+' &middot; rx '+D.textRx+' text / '+D.binRx+' bin'+(D.upS>=0?' &middot; up '+D.upS+' s':'');
$('rrel').style.display=R.managed?'':'none';
$('lserp').checked=!!st.serpentine;$('lflip').checked=!!st.flipx;$('lcol').checked=!!st.colmajor;$('lrot').value=String(st.rotate);
$('st').innerHTML='Mode: <b>'+esc(st.modeLabel||st.mode)+'</b>'+(st.mode==='demo'?' (now: '+esc(st.demoLabel)+')':'')+'<br>Clock: '+(st.timeSynced?'time set':'waiting for time'+(st.net==='ap'?' (hotspot: sent from this page)':' (NTP)'))+'<br>Network: '+(st.net==='ap'?'hotspot ':'Wi-Fi ')+esc(st.ssid)+'<br>IP: '+esc(st.ip)+' (rgb-pixel-panel.local)<br>Brightness applied: '+esc(st.brightness)+'<br>Colors: '+esc(st.colors.join(', ')||'none')+'<br>Text: '+esc(st.text||'(none)')+'<br>Uptime: '+esc(st.uptime)+' s'}
const mmss=ms=>{const s=Math.max(0,ms)/1000;return s.toFixed(1)+' s'};
const sh=()=>{const S=st.show||{};const run=S.state==='running';
$('shp').max=Math.max(1,S.totalMs||1);$('shp').value=run||S.state==='done'?Math.min(S.elapsedMs,S.totalMs||S.elapsedMs):0;
$('shs').innerHTML=run?('Playing <b>'+esc(S.script)+'</b>: step '+(S.step+1)+'/'+S.steps+' <b>'+esc(S.label)+'</b> &middot; '+mmss(S.elapsedMs)+' / ~'+mmss(S.totalMs)):S.state==='done'?('Finished <b>'+esc(S.script)+'</b> ('+mmss(S.elapsedMs)+'). The panel stays off.'):('Idle &middot; BOOT or Start plays <b>'+esc(S.last||'social')+'</b>');
$('sh1').classList.toggle('on',run&&S.script==='social');$('sh2').classList.toggle('on',run&&S.script==='full');
if(S.remoteDrops)$('shs').innerHTML+=' &middot; ignored '+S.remoteDrops+' remote messages'};
let shj=null;
const fmtScript=o=>'{"seed":'+(o.seed||0)+',"steps":[\n'+o.steps.map(s=>' '+JSON.stringify(s)).join(',\n')+'\n]}';
const shLoad=async()=>{try{const r=await fetch('/api/show',{cache:'no-store'});shj=await r.json();shShow()}catch(e){$('she').textContent='Could not load scripts'}};
const shShow=()=>{if(!shj)return;const n=$('shn').value,s=shj.scripts[n];$('sht').value=fmtScript(s.script);$('shc').textContent=s.custom?'(edited)':'(built-in)'};
$('shd').addEventListener('toggle',()=>{if($('shd').open)shLoad()});
$('shn').onchange=shShow;
$('shsave').onclick=async()=>{const r=await fetch('/api/show?name='+$('shn').value,{method:'POST',body:$('sht').value});const j=await r.json();
if(r.ok){shj=j;shShow();$('she').textContent='Saved. It plays the next time you start it.'}else $('she').textContent='Not saved: '+(j.error||r.status)};
$('shreset').onclick=async()=>{if(!confirm('Reset this script to the built-in version?'))return;const r=await fetch('/api/show?name='+$('shn').value+'&reset=1',{method:'POST'});shj=await r.json();shShow();$('she').textContent='Reset to the built-in script.'};
$('sh1').onclick=()=>set('mode=show&script=social');$('sh2').onclick=()=>set('mode=show&script=full');$('shx').onclick=()=>set('mode=show&script=stop');
document.body.addEventListener('click',e=>{const m=e.target.dataset&&e.target.dataset.m;if(m)set('mode='+m)});
$('dsec').onchange=e=>{let v=Math.round(+e.target.value||30);v=Math.min(300,Math.max(5,v));e.target.value=v;set('demo='+v)};
$('sw').onclick=e=>{const c=e.target.dataset.c;if(!c)return;let s=st.colors.slice(),i=s.indexOf(c);if(i>=0)s.splice(i,1);else if(s.length<8)s.push(c);set('colors='+(s.join(',')||'none'))};
$('pick').onchange=e=>set('colors='+e.target.value.slice(1));
$('clr').onclick=()=>set('colors=none');
$('br').oninput=e=>{$('bv').textContent=e.target.value};
$('br').onchange=async e=>{await set('brightness='+e.target.value);$('br').value=st.brightness;$('bv').textContent=st.brightness};
$('lserp').onchange=e=>set('serpentine='+(e.target.checked?1:0));
$('lflip').onchange=e=>set('flipx='+(e.target.checked?1:0));
$('lcol').onchange=e=>set('colmajor='+(e.target.checked?1:0));
$('lrot').onchange=e=>set('rotate='+e.target.value);
$('rrel').onclick=()=>set('managed=0');
$('rsave').onclick=()=>set('remote_url='+encodeURIComponent($('rurl').value.trim()));
$('rurl').addEventListener('keydown',e=>{if(e.key==='Enter'){e.preventDefault();$('rsave').click()}});
$('ren').onchange=e=>set('remote='+(e.target.checked?1:0));
// Live preview: /api/frame = {w,h,hex}, drawn as the printed diffuser (or raw dots).
const pv=$('pv');let pvBusy=0,lastFrame=null;
const drawFrame=f=>{lastFrame=f;Diffuser.draw(pv,f,{brightness:st.brightness});$('pvm').textContent=f.mode?'('+f.mode+')':''};
const syncPv=()=>{['pvdiff','pvraw'].forEach(id=>$(id).classList.toggle('on',(id==='pvraw'?'raw':'diffuser')===Diffuser.view()))};
$('pvdiff').onclick=()=>{Diffuser.setView('diffuser');syncPv();if(lastFrame)drawFrame(lastFrame)};
$('pvraw').onclick=()=>{Diffuser.setView('raw');syncPv();if(lastFrame)drawFrame(lastFrame)};
syncPv();addEventListener('resize',()=>{if(lastFrame)drawFrame(lastFrame)});
const pollFrame=async()=>{if(!document.hidden&&!pvBusy&&!busy){pvBusy=1;try{const r=await fetch('/api/frame',{cache:'no-store'});if(r.ok)drawFrame(await r.json())}catch(e){}pvBusy=0}setTimeout(pollFrame,160)};
pollFrame();
const sendText=()=>set('mode=text&text='+encodeURIComponent($('txt').value))
$('txt').addEventListener('change',sendText);
$('txt').addEventListener('keydown',e=>{if(e.key==='Enter'){e.preventDefault();$('txt').blur()}});
let tick=0;setInterval(()=>{tick++;if(!busy&&(tick%3===0||(st.show&&st.show.state==='running')))call('/api/state')},1000);
loadModes();
call('/api/state');
</script></body></html>)HTML";
