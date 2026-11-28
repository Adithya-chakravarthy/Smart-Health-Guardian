#pragma once
// Dashboard page, served from flash. Plain JS + canvas, no CDN, because in AP
// mode the phone has no internet.
// The charset meta is important - without it SpO₂ showed up as "SpOâ‚‚".

static const char INDEX_HTML[] PROGMEM = R"html(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Smart Health Guardian</title>
<style>
*{box-sizing:border-box}
body{margin:0;padding:14px;background:#111;color:#eee;font-family:Roboto,Arial,sans-serif}
h1{text-align:center;font-size:24px;margin:6px 0 2px}
.sub{text-align:center;color:#999;font-size:13px;margin-bottom:10px}
#banner{border-radius:10px;padding:10px;text-align:center;font-weight:bold;margin:0 auto 12px;max-width:720px;background:#1b5e20}
#banner.alert{background:#b71c1c;animation:blink 1s infinite alternate}
@keyframes blink{to{background:#e53935}}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:10px;max-width:720px;margin:0 auto}
.card{background:#222;border-radius:10px;padding:10px;text-align:center}
.card .l{font-size:15px;color:#ddd}
.card .v{font-size:34px;color:#00e676;margin-top:2px}
.card .u{font-size:12px;color:#888}
.card.bad .v{color:#ff5252}
.card.na .v{color:#666}
#fallCard button{margin-top:6px;background:#444;color:#fff;border:0;border-radius:6px;padding:5px 10px;display:none}
#fallCard.bad button{display:inline-block}
.panel{background:#222;border-radius:10px;padding:10px;max-width:720px;margin:12px auto 0}
.panel h3{margin:0 0 6px;font-size:15px;font-weight:normal;text-align:center}
canvas{width:100%;background:#000;border-radius:8px;display:block}
#ecg{height:160px}
.trend{height:80px;margin-top:6px}
.tl{font-size:12px;color:#999;margin-top:6px}
#foot{text-align:center;color:#777;font-size:12px;margin-top:12px}
</style></head><body>
<h1>Smart Health Guardian</h1>
<div class="sub">ESP32 live vitals</div>
<div id="banner">Connecting…</div>

<div class="grid">
  <div class="card" id="hrCard"><div class="l">Heart Rate</div><div class="v" id="hr">--</div><div class="u">bpm</div></div>
  <div class="card" id="spCard"><div class="l">SpO₂</div><div class="v" id="sp">--</div><div class="u">%</div></div>
  <div class="card" id="tCard"><div class="l">Temp</div><div class="v" id="t">--</div><div class="u">°C</div></div>
  <div class="card"><div class="l">Roll | Pitch</div><div class="v" id="rp">--</div><div class="u">degrees</div></div>
  <div class="card" id="fallCard"><div class="l">Fall Status</div><div class="v" id="fall" style="font-size:24px">--</div>
    <button onclick="ack()">Clear</button></div>
</div>

<div class="panel"><h3>ECG <span id="lo" style="color:#ff5252"></span></h3><canvas id="ecg" width="700" height="160"></canvas></div>

<div class="panel"><h3>Last 2 minutes</h3>
  <div class="tl">Heart rate (bpm)</div><canvas class="trend" id="cHr" width="700" height="80"></canvas>
  <div class="tl">SpO₂ (%)</div><canvas class="trend" id="cSp" width="700" height="80"></canvas>
  <div class="tl">Temperature (°C)</div><canvas class="trend" id="cT" width="700" height="80"></canvas>
</div>
<div id="foot"></div>

<script>
const $=id=>document.getElementById(id);
const NAMES={FALL:'FALL DETECTED',TEMP_HIGH:'High temperature',HR_HIGH:'High heart rate',HR_LOW:'Low heart rate',SPO2_LOW:'Low SpO₂',LEADS_OFF:'ECG leads off'};
let ecgNext=0, ecgFs=100, ecg=[];
const ECG_SHOW=500;

function setCard(card,el,valid,val,d,bad){
  el.textContent=valid?val.toFixed(d):'--';
  $(card).className='card'+(!valid?' na':bad?' bad':'');
}

async function poll(){
  try{
    const d=await (await fetch('/data',{cache:'no-store'})).json();
    setCard('hrCard',$('hr'),d.hr_valid,d.hr,0,d.alerts.includes('HR_HIGH')||d.alerts.includes('HR_LOW'));
    setCard('spCard',$('sp'),d.spo2_valid,d.spo2,0,d.alerts.includes('SPO2_LOW'));
    setCard('tCard',$('t'),d.temp_valid,d.temp,1,d.alerts.includes('TEMP_HIGH'));
    $('rp').textContent=d.motion_ok?`${d.roll.toFixed(0)} | ${d.pitch.toFixed(0)}`:'--';
    $('fall').textContent=d.fall?'FALL DETECTED':'Normal';
    $('fallCard').className='card'+(d.fall?' bad':'');
    const crit=d.alerts.filter(a=>a!=='LEADS_OFF');
    const b=$('banner');
    if(crit.length){b.className='alert';b.textContent='ALERT: '+crit.map(a=>NAMES[a]||a).join(' · ');}
    else{b.className='';b.textContent=d.finger?'All vitals normal':'Normal · place finger on the sensor';}
    $('lo').textContent=d.leads_off?'(leads off)':'';
    $('foot').textContent=`${d.ap?'AP mode':'Wi-Fi '+d.rssi+' dBm'} · up ${Math.floor(d.uptime/60)} min · ${new Date().toLocaleTimeString()}`;
  }catch(e){$('banner').className='alert';$('banner').textContent='Lost connection to the device';}
}

async function pollEcg(){
  try{
    const d=await (await fetch('/ecg?since='+ecgNext,{cache:'no-store'})).json();
    ecgFs=d.fs; ecgNext=d.next;
    ecg=ecg.concat(d.samples); if(ecg.length>ECG_SHOW) ecg=ecg.slice(-ECG_SHOW);
    drawEcg();
  }catch(e){}
}

function drawEcg(){
  const c=$('ecg'),x=c.getContext('2d'),w=c.width,h=c.height;
  x.fillStyle='#000';x.fillRect(0,0,w,h);
  x.strokeStyle='#103010';x.lineWidth=1;
  for(let gx=0;gx<w;gx+=w/(ECG_SHOW/ecgFs*5)){x.beginPath();x.moveTo(gx,0);x.lineTo(gx,h);x.stroke();}
  if(ecg.length<2)return;
  let lo=Math.min(...ecg),hi=Math.max(...ecg);if(hi-lo<50){hi+=25;lo-=25;}
  x.strokeStyle='#00e676';x.lineWidth=1.5;x.beginPath();
  ecg.forEach((v,i)=>{const px=i*w/(ECG_SHOW-1),py=h-6-(v-lo)/(hi-lo)*(h-12);i?x.lineTo(px,py):x.moveTo(px,py);});
  x.stroke();
}

function drawTrend(id,vals,lo,hi,col){
  const c=$(id),x=c.getContext('2d'),w=c.width,h=c.height;
  x.clearRect(0,0,w,h);x.fillStyle='#000';x.fillRect(0,0,w,h);
  const v=vals.filter(a=>a!==null);
  if(v.length){lo=Math.min(lo,...v);hi=Math.max(hi,...v);}
  x.fillStyle='#666';x.font='10px sans-serif';x.fillText(hi.toFixed(0),2,10);x.fillText(lo.toFixed(0),2,h-3);
  x.strokeStyle=col;x.lineWidth=1.5;x.beginPath();let pen=false;
  vals.forEach((a,i)=>{if(a===null){pen=false;return;}const px=i*w/Math.max(vals.length-1,1),py=h-4-(a-lo)/(hi-lo||1)*(h-8);pen?x.lineTo(px,py):x.moveTo(px,py);pen=true;});
  x.stroke();
}

async function pollHistory(){
  try{
    const d=await (await fetch('/history',{cache:'no-store'})).json();
    drawTrend('cHr',d.hr,50,110,'#00e676');
    drawTrend('cSp',d.spo2,90,100,'#40c4ff');
    drawTrend('cT',d.temp,30,38,'#ffab40');
  }catch(e){}
}

async function ack(){await fetch('/ack',{method:'POST'});poll();}

poll();pollEcg();pollHistory();
setInterval(poll,1000);
setInterval(pollEcg,250);
setInterval(pollHistory,2000);
</script></body></html>)html";
