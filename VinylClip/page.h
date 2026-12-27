#pragma once
// The control page your phone opens. It draws the design and sends a picture.
const char page[] PROGMEM = R"PAGE(<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1,viewport-fit=cover"><title>Vinyl Clip</title>
<style>
*{box-sizing:border-box}[hidden]{display:none!important}
body{margin:0 auto;max-width:460px;padding:20px 18px 60px;background:#faf6f1;color:#1d1a20;font:16px/1.4 -apple-system,BlinkMacSystemFont,system-ui,sans-serif}
h1{font-size:24px;letter-spacing:-.6px;margin:0}h2{font-size:17px;margin:0 0 12px}
#c{display:block;width:240px;height:240px;margin:18px auto;border-radius:50%;box-shadow:0 0 0 8px #1d1a20,0 10px 24px #0003;background:#000}
section{background:#fff;border:1px solid #e8e0d8;border-radius:16px;padding:16px;margin-top:16px}
label{display:block;font-size:14px;margin-top:12px}label.in{display:flex;justify-content:space-between;align-items:center;gap:12px}
input:not([type=color]):not([type=range]),select,textarea{width:100%;font:inherit;padding:10px;border:1px solid #cfc5bb;border-radius:10px;background:#fff;color:inherit;margin-top:4px}
label.in select{width:auto}input[type=range]{width:100%;accent-color:#c8284a}input[type=color]{width:52px;height:36px;padding:0;border:0;background:none}
button{font:600 16px system-ui;padding:12px 14px;border-radius:12px;border:1px solid #cfc5bb;background:#fff;color:inherit}
button.go{width:100%;background:#c8284a;border-color:#c8284a;color:#fff;margin-top:14px}button:disabled{opacity:.5}
.tabs{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}.tabs button{padding:10px 2px}.tabs button.on{background:#1d1a20;color:#fff}
#msg{min-height:22px;text-align:center;margin-top:10px}#now{color:#5d545f;font-size:14px;margin:4px 0 0}p{margin:8px 0;font-size:14px;color:#5d545f}
</style>
<h1>Vinyl Clip</h1><div id=now>Preview only. Open this page from your clip to send.</div>
<canvas id=c width=720 height=720></canvas>
<section><h2>Your design</h2>
<div class=tabs><button data-t=text>Text</button><button data-t=ring>Ring</button><button data-t=photo>Photo</button><button data-t=draw>Draw</button></div>
<div id=pText><label>Message<textarea id=words rows=2 maxlength=80>hello!</textarea></label><label>Size<input type=range id=size min=20 max=120 value=64></label></div>
<div id=pRing hidden><label>Words around the edge<input id=ring maxlength=60 value="now playing: my life"></label><label>Middle<input id=mid maxlength=12 value="♥"></label></div>
<div id=pPhoto hidden><label>Choose a photo<input type=file id=file accept="image/*"></label><label>Zoom<input type=range id=zoom min=100 max=300 value=100></label><label>Left / right<input type=range id=px min=0 max=100 value=50></label><label>Up / down<input type=range id=py min=0 max=100 value=50></label></div>
<div id=pDraw hidden><p>Draw on the circle above with your finger.</p><label>Brush<input type=range id=brush min=2 max=30 value=8></label><button id=clear>Clear drawing</button></div>
<label class=in>Colour<input type=color id=ink value="#fff2c9"></label><label class=in>Background<input type=color id=bg value="#7a1330"></label>
<label class=in>Motion<select id=motion><option value=0>Still</option><option value=1>Spin</option><option value=2>Scroll</option></select></label>
<label>Speed<input type=range id=speed min=10 max=200 value=60></label>
<button class=go id=send>Send to clip</button></section>
<section><h2>Music</h2>
<label class=in>Show<select id=show><option value=0>Song, then my design</option><option value=1>Only songs</option><option value=2>Only my design</option></select></label>
<label class=in>Look<select id=vinyl><option value=1>Vinyl record</option><option value=0>Full cover</option></select></label>
<label class=in>Spin<select id=spin><option value=1>Slow</option><option value=2>Real record speed</option><option value=0>Off</option></select></label></section>
<section><h2>Screen</h2><label class=in>Turn<select id=turn><option value=0>0°</option><option value=1>90°</option><option value=2>180°</option><option value=3>270°</option></select></label></section>
<section><h2>iPhone hotspot</h2><p>The clip uses this to download covers. On your iPhone, the name is in Settings > General > About, and the password is in Settings > Personal Hotspot. Turn on Maximize Compatibility there too.</p>
<label>iPhone name<input id=ssid maxlength=32 autocomplete=off></label><label>Hotspot password<input id=pass type=password maxlength=63 autocomplete=off></label>
<button class=go id=wifi>Save and restart clip</button></section>
<div id=msg role=status></div>
<script>
const $=i=>document.getElementById(i),key='@KEY@',demo=key[0]=='@',c=$('c'),g=c.getContext('2d'),say=t=>$('msg').textContent=t
const sheet=(w=240)=>{const s=document.createElement('canvas');s.width=w*3;s.height=720;return s}
const F='-apple-system,BlinkMacSystemFont,system-ui,sans-serif'
let tab='text',photo=null,ink=sheet(),art=null,busy=false,stale=true
function text(){
 const line=$('words').value.replace(/\s+/g,' ').trim()||'♥',scroll=$('motion').value=='2',size=+$('size').value*3
 if(scroll){
  const m=sheet().getContext('2d');m.font='800 '+size+'px '+F
  const w=Math.max(240,Math.min(1440,Math.ceil(m.measureText(line).width/3+60))),s=sheet(w),k=s.getContext('2d')
  k.fillStyle=$('bg').value;k.fillRect(0,0,s.width,720);k.fillStyle=$('ink').value
  k.font=m.font;k.textAlign='center';k.textBaseline='middle';k.fillText(line,s.width/2,360,s.width-120);return s
 }
 const s=sheet(),k=s.getContext('2d');k.fillStyle=$('bg').value;k.fillRect(0,0,720,720)
 k.fillStyle=$('ink').value;k.textAlign='center';k.textBaseline='middle'
 // Shrink until every line fits inside the circle.
 for(let z=size;z>=24;z-=3){
  k.font='800 '+z+'px '+F
  const rows=[]
  for(const part of ($('words').value.trim()||'♥').split('\n')){
   let row=''
   for(const word of part.split(/\s+/)){const next=row?row+' '+word:word;if(row&&k.measureText(next).width>600){rows.push(row);row=word}else row=next}
   rows.push(row)
  }
  const gap=z*1.12,top=360-(rows.length-1)*gap/2
  const fits=rows.every((r,i)=>{const y=Math.abs(top+i*gap-360)+z*.45;return y<330&&k.measureText(r).width<=2*Math.sqrt(330*330-y*y)})
  if(fits||z<27){rows.forEach((r,i)=>k.fillText(r,360,top+i*gap,640));break}
 }
 return s
}
function ring(){
 const s=sheet(),k=s.getContext('2d');k.fillStyle=$('bg').value;k.fillRect(0,0,720,720);k.fillStyle=$('ink').value
 k.textAlign='center';k.textBaseline='middle'
 const words=($('ring').value.trim()||'♥')+'  •  ',seg=window.Intl&&Intl.Segmenter?[...new Intl.Segmenter().segment(words)].map(x=>x.segment):[...words]
 let z=78,widths,total
 do{z-=2;k.font='700 '+z+'px '+F;widths=seg.map(x=>k.measureText(x).width);total=widths.reduce((a,b)=>a+b,0)}while(total>1850&&z>22)
 const R=345-z*.6,copies=Math.max(1,Math.floor(2*Math.PI*R/total)),step=2*Math.PI/copies
 for(let n=0;n<copies;n++){let at=n*step
  seg.forEach((x,i)=>{const a=at+(widths[i]/2)/total*step;k.save();k.translate(360,360);k.rotate(a);k.translate(0,-R);k.fillText(x,0,0);k.restore();at+=widths[i]/total*step})}
 k.font='800 220px '+F;k.fillText($('mid').value,360,372,380);return s
}
function pic(){
 const s=sheet(),k=s.getContext('2d');k.fillStyle=$('bg').value;k.fillRect(0,0,720,720)
 if(photo){const z=Math.max(720/photo.width,720/photo.height)*$('zoom').value/100,w=photo.width*z,h=photo.height*z
  k.drawImage(photo,(720-w)*$('px').value/100,(720-h)*$('py').value/100,w,h)}
 else{k.fillStyle=$('ink').value;k.font='600 48px '+F;k.textAlign='center';k.fillText('Choose a photo',360,370)}
 return s
}
function drawn(){const s=sheet(),k=s.getContext('2d');k.fillStyle=$('bg').value;k.fillRect(0,0,720,720);k.drawImage(ink,0,0);return s}
function build(){art={text,ring,photo:pic,draw:drawn}[tab]();stale=false}
function frame(t){
 if(stale)build()
 const m=$('motion').value,v=+$('speed').value*t/1000
 g.clearRect(0,0,720,720);g.save()
 if(m=='1'){g.translate(360,360);g.rotate(v%360*Math.PI/180);g.translate(-360,-360);g.drawImage(art,0,0)}
 else if(m=='2'){const x=v*3%art.width;g.drawImage(art,-x,0);g.drawImage(art,art.width-x,0)}
 else g.drawImage(art,0,0)
 g.restore();requestAnimationFrame(frame)
}
function choose(t){
 tab=t;for(const b of document.querySelectorAll('.tabs button'))b.classList.toggle('on',b.dataset.t==t)
 for(const n of ['Text','Ring','Photo','Draw'])$('p'+n).hidden=n.toLowerCase()!=t
 $('motion').options[2].disabled=t!='text'
 $('motion').value=t=='ring'?'1':t=='text'?$('motion').value:'0'
 c.style.touchAction=t=='draw'?'none':'auto';stale=true
}
for(const b of document.querySelectorAll('.tabs button'))b.onclick=()=>choose(b.dataset.t)
for(const i of ['words','size','ring','mid','zoom','px','py','ink','bg','motion'])$(i).addEventListener('input',()=>stale=true)
$('file').onchange=async()=>{
 const f=$('file').files[0];if(!f)return
 const u=URL.createObjectURL(f),im=new Image()
 try{im.src=u;await im.decode();photo=im;say('');stale=true}catch{say('That photo did not open. Try a JPEG or PNG.')}finally{URL.revokeObjectURL(u)}
}
let pen=null
const at=e=>{const r=c.getBoundingClientRect();return[(e.clientX-r.left)*720/r.width,(e.clientY-r.top)*720/r.height]}
c.onpointerdown=e=>{if(tab!='draw')return;$('motion').value='0';c.setPointerCapture(e.pointerId);pen=at(e);c.onpointermove(e)}
c.onpointermove=e=>{if(!pen)return;const p=at(e),k=ink.getContext('2d');k.lineCap='round';k.lineWidth=$('brush').value*3;k.strokeStyle=$('ink').value;k.beginPath();k.moveTo(...pen);k.lineTo(p[0]+.1,p[1]);k.stroke();pen=p;stale=true}
c.onpointerup=c.onpointercancel=()=>pen=null
$('clear').onclick=()=>{ink=sheet();stale=true}
async function post(url,body,good){
 if(demo)return say('This is only a preview. Open the page from your clip to send.')
 if(busy)return say('Still sending. Try again in a moment.')
 busy=true;say('Sending…')
 const stop=new AbortController(),timer=setTimeout(()=>stop.abort(),30000)
 try{const r=await fetch(url,{method:'POST',headers:{'X-Clip':key},body,signal:stop.signal}),t=await r.text();say(r.ok&&t=='ok'?good:t||'The clip said no. Reload and try again.');return r.ok}
 catch{say('Could not reach the clip. Check the Wi-Fi and reload.')}finally{clearTimeout(timer);busy=false}
}
const pack=async(s,q)=>{const b=await new Promise(r=>s.toBlob(r,'image/jpeg',q));return b.size>190000&&q>.3?pack(s,q-.15):b}
const jpeg=()=>{build();const s=document.createElement('canvas');s.width=art.width/3;s.height=240;const k=s.getContext('2d');k.imageSmoothingQuality='high';k.drawImage(art,0,0,s.width,240);return pack(s,.9)}
$('send').onclick=async()=>{
 if(tab=='photo'&&!photo)return say('Choose a photo first.')
 const d=new FormData();d.append('screen',await jpeg(),'design.jpg')
 post('/design?motion='+$('motion').value+'&speed='+$('speed').value,d,'Your design is on the clip')
}
const prefs=['show','vinyl','spin','turn']
for(const i of prefs)$(i).onchange=()=>post('/settings?'+i+'='+$(i).value,null,'Saved')
$('wifi').onclick=()=>post('/wifi',new URLSearchParams({name:$('ssid').value.trim(),pass:$('pass').value}),'Saved. Now turn on Personal Hotspot and keep that screen open for a minute.')
let first=true
async function status(){
 if(!busy)try{const s=await(await fetch('/status',{headers:{'X-Clip':key}})).json()
 $('now').textContent=!s.phone?'Not paired yet. Open Settings > Bluetooth and tap Vinyl Clip.':s.title?(s.playing?'Playing: ':'Paused: ')+s.title+(s.artist?' by '+s.artist:'')+(s.cover?'':s.online?' (looking for cover)':' (no internet for cover)'):'iPhone paired. Play a song.'
 if(first){for(const i of prefs)$(i).value=s[i];first=false}}catch{$('now').textContent='Clip not reachable'}
 setTimeout(status,4000)
}
choose('text');requestAnimationFrame(frame);if(!demo)status()
</script></html>)PAGE";
