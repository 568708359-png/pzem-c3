#pragma once

// 设备内置网页（存在 flash 里，不依赖外网 CDN，断网也能打开）
// 修改界面后重新烧录即可；preview.html 由脚本从本文件抽取生成

static const char INDEX_HTML[] PROGMEM = R"UI(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0b0e13">
<title>电量计</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
:root{
  --bg:#0b0e13;--card:#151a22;--card2:#1c2330;--line:#232c38;
  --txt:#e7edf5;--dim:#8a94a6;--acc:#f5a524;--ok:#34d399;--bad:#f87171;--blue:#60a5fa;
}
html,body{background:var(--bg);color:var(--txt)}
body{font:14px/1.55 -apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif;
  padding:16px;max-width:1080px;margin:0 auto;-webkit-font-smoothing:antialiased}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:14px;flex-wrap:wrap}
.brand{display:flex;align-items:center;gap:9px;font-size:15px;font-weight:500}
.dot{width:7px;height:7px;border-radius:50%;background:var(--ok);box-shadow:0 0 0 3px rgba(52,211,153,.14);transition:.3s}
.dot.off{background:var(--bad);box-shadow:0 0 0 3px rgba(248,113,113,.14)}
.meta{font-size:12px;color:var(--dim);font-variant-numeric:tabular-nums}
.hright{display:flex;align-items:center;gap:12px}
.gear{display:inline-flex;align-items:center;justify-content:center;width:30px;height:30px;
  border-radius:9px;border:1px solid var(--line);background:var(--card2);color:var(--dim);transition:.15s}
.gear:hover{color:var(--acc);border-color:#33404f}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px}
.hero{display:flex;align-items:flex-end;justify-content:space-between;gap:16px;flex-wrap:wrap;margin-bottom:12px}
.pwrap{display:flex;align-items:baseline;gap:6px}
.pnum{font-size:46px;font-weight:500;line-height:1;letter-spacing:-1.5px;font-variant-numeric:tabular-nums}
.punit{font-size:15px;color:var(--dim)}
.psub{font-size:12px;color:var(--dim);margin-top:8px}
.side{display:flex;gap:22px}
.side .k{font-size:11px;color:var(--dim);letter-spacing:.3px}
.side .v{font-size:19px;font-variant-numeric:tabular-nums;margin-top:2px}
#spark{width:100%;height:56px;display:block;margin-top:6px}
.tiles{display:grid;grid-template-columns:repeat(auto-fit,minmax(104px,1fr));gap:10px;margin-bottom:12px}
.tile{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:12px 14px}
.tile .k{font-size:11.5px;color:var(--dim)}
.tile .v{font-size:20px;font-variant-numeric:tabular-nums;margin-top:3px;font-weight:400}
.tile .u{font-size:11px;color:var(--dim);margin-left:2px}
.tabs{display:flex;gap:6px;flex-wrap:wrap;margin-bottom:12px}
.tab{background:var(--card2);border:1px solid var(--line);color:var(--dim);font-size:12px;
  padding:5px 11px;border-radius:999px;cursor:pointer;transition:.15s;font-family:inherit}
.tab:hover{border-color:#33404f;color:var(--txt)}
.tab.on{background:var(--acc);border-color:var(--acc);color:#1a1206;font-weight:500}
.chartbox{position:relative}
#chart{display:block;width:100%;height:240px}
.sum{display:flex;gap:18px;margin-top:10px;font-size:12px;color:var(--dim);flex-wrap:wrap}
.sum b{color:var(--txt);font-weight:500;font-variant-numeric:tabular-nums}
.row{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-top:14px;padding-top:14px;border-top:1px solid var(--line)}
label{font-size:12px;color:var(--dim)}
input[type=number]{background:var(--card2);border:1px solid var(--line);color:var(--txt);border-radius:9px;
  padding:7px 10px;width:96px;font-family:inherit;font-size:13px;font-variant-numeric:tabular-nums;outline:none}
input[type=number]:focus{border-color:var(--acc)}
button{font-family:inherit;font-size:12.5px;padding:7px 14px;border-radius:9px;cursor:pointer;
  border:1px solid var(--line);background:var(--card2);color:var(--txt);transition:.15s}
button:hover{border-color:#33404f}
button.pri{background:var(--acc);border-color:var(--acc);color:#1a1206;font-weight:500}
button.danger{color:var(--bad)}
.spacer{flex:1}
.foot{color:var(--dim);font-size:11.5px;text-align:center;margin:16px 0 6px;line-height:1.7}
a{color:var(--blue);text-decoration:none}
.ttl{display:flex;align-items:center;justify-content:space-between;gap:10px;font-size:12.5px;color:var(--dim);margin-bottom:10px}
.tiers{display:flex;gap:5px;margin-bottom:9px}
.tseg{flex:1;min-width:0;background:var(--card2);border:1px solid var(--line);border-radius:9px;
  padding:9px 6px;text-align:center;font-size:11.5px;color:var(--dim);overflow:hidden;white-space:nowrap;transition:.2s}
.tseg b{display:block;font-size:12.5px;font-weight:500;margin-bottom:3px;color:var(--txt)}
.tseg.on{background:rgba(245,165,36,.13);border-color:var(--acc)}
.tseg.on b{color:var(--acc)}
.chk{display:inline-flex;align-items:center;gap:7px;font-size:12px;color:var(--dim);cursor:pointer;user-select:none}
.chk input{accent-color:var(--acc);width:15px;height:15px;cursor:pointer}
.frow{display:flex;align-items:center;gap:10px;margin-top:9px}
.frow label{flex:0 0 76px;font-size:12px;color:var(--dim)}
.fi{flex:1;min-width:0;background:var(--card2);border:1px solid var(--line);color:var(--txt);
  border-radius:9px;padding:8px 10px;font-family:inherit;font-size:12.5px;outline:none;transition:.15s}
.fi:focus{border-color:var(--acc)}
.fi::placeholder{color:#5a6474}
.banner{background:rgba(245,165,36,.11);border:1px solid rgba(245,165,36,.35);border-radius:12px;
  padding:11px 14px;font-size:12.5px;line-height:1.7;margin-bottom:12px;display:none}
.banner.show{display:block}
.banner b{color:var(--acc);font-weight:500}
.row b{font-weight:500;color:var(--txt);font-variant-numeric:tabular-nums}
#toast{position:fixed;left:50%;bottom:26px;transform:translate(-50%,20px);background:#222c3a;color:var(--txt);
  font-size:13px;padding:9px 18px;border-radius:10px;border:1px solid var(--line);opacity:0;pointer-events:none;transition:.25s}
#toast.show{opacity:1;transform:translate(-50%,0)}
@media(max-width:560px){
  .pnum{font-size:38px}.hero{gap:10px}.side{gap:16px}.side .v{font-size:16px}
  body{padding:12px}
}
</style>
</head>
<body>
<header>
  <div class="brand"><span class="dot" id="dot"></span><span id="title">电量计</span></div>
  <div class="hright">
    <span class="meta" id="meta">连接中…</span>
    <a class="gear" href="/setup" title="设置" aria-label="设置"><svg viewBox="0 0 24 24" width="16" height="16" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/></svg></a>
  </div>
</header>

<div class="banner" id="apbanner">
  <b>配网模式</b> —— 设备还没有连上路由器。用手机连 WiFi
  <b id="apssid">PZEM-C3-Setup</b>（密码 <b>pzem12345</b>），
  然后点右上角的齿轮进入<b>设置</b>，填好家里 WiFi 保存即可。
</div>

<div class="card" style="margin-bottom:12px">
  <div class="hero">
    <div>
      <div class="pwrap"><span class="pnum" id="p">--</span><span class="punit">W</span></div>
      <div class="psub"><span id="state">连接中…</span></div>
    </div>
    <div class="side">
      <div><div class="k">今日用电</div><div class="v"><span id="today">--</span><span class="u" style="font-size:11px;color:var(--dim)"> kWh</span></div></div>
      <div><div class="k">今日电费</div><div class="v">¥ <span id="cost">--</span></div></div>
    </div>
  </div>
  <canvas id="spark"></canvas>
</div>

<div class="tiles">
  <div class="tile"><div class="k">电压</div><div class="v"><span id="v">--</span><span class="u">V</span></div></div>
  <div class="tile"><div class="k">电流</div><div class="v"><span id="a">--</span><span class="u">A</span></div></div>
  <div class="tile"><div class="k">功率因数</div><div class="v" id="pf">--</div></div>
  <div class="tile"><div class="k">电网频率</div><div class="v"><span id="f">--</span><span class="u">Hz</span></div></div>
  <div class="tile"><div class="k">累计电量</div><div class="v"><span id="e">--</span><span class="u">kWh</span></div></div>
  <div class="tile"><div class="k">本月用电</div><div class="v"><span id="mkwh">--</span><span class="u">kWh</span></div></div>
  <div class="tile"><div class="k">本月电费</div><div class="v">¥<span id="mcost">--</span></div></div>
  <div class="tile"><div class="k">今日峰值</div><div class="v"><span id="pmax">--</span><span class="u">W</span></div></div>
</div>

<div class="card">
  <div class="tabs">
    <button class="tab" data-r="1h">1 小时</button>
    <button class="tab on" data-r="24h">24 小时</button>
    <button class="tab" data-r="48h">48 小时</button>
    <button class="tab" data-r="7d">7 天</button>
    <button class="tab" data-r="30d">30 天</button>
    <button class="tab" data-r="60d">60 天</button>
    <button class="tab" data-r="1y">1 年</button>
  </div>
  <div class="chartbox"><canvas id="chart"></canvas></div>
  <div class="sum">
    <span>峰值 <b id="smax">--</b></span>
    <span>平均 <b id="savg">--</b></span>
    <span>合计 <b id="ssum">--</b></span>
    <span id="sunit"></span>
  </div>
</div>

<div class="card" style="margin-top:12px">
  <div class="ttl">
    <span>电价 · 广东居民阶梯（一户一表）</span>
    <span id="season">--</span>
  </div>
  <div class="tiers">
    <div class="tseg" id="seg1"><b>第一档</b><span id="segL1">0–260</span></div>
    <div class="tseg" id="seg2"><b>第二档</b><span id="segL2">261–600</span></div>
    <div class="tseg" id="seg3"><b>第三档</b><span id="segL3">601 以上</span></div>
  </div>
  <div class="row" style="margin-top:0;padding-top:0;border:0">
    <span>当前单价 ¥<b id="rate">--</b> /kWh</span>
    <span class="spacer"></span>
    <span id="gap">--</span>
  </div>
  <div class="row">
    <span style="font-size:12px;color:var(--dim)">计费参数在设置里调整</span>
    <span class="spacer"></span>
    <a href="/api/export?r=1h" style="font-size:12px">导出 CSV</a>
    <a href="/setup" style="font-size:12px">设置</a>
  </div>
</div>

<div class="foot">
  ESP32-C3 + PZEM-004T v3.0 · 数据保存在设备本地<br>
  <span id="fw"></span>
</div>
<div id="toast"></div>

<script>
var $ = function(s){ return document.querySelector(s); };
var S = { range:'24h', hist:null, live:null, spark:[], timer:null, lastP:null, fw:'' };

function fmt(v, d){
  if(v === null || v === undefined || isNaN(v)) return '--';
  return Number(v).toFixed(d === undefined ? 1 : d);
}
function pad2(n){ return n < 10 ? '0' + n : '' + n; }
function toast(msg){
  var t = $('#toast'); t.textContent = msg; t.classList.add('show');
  clearTimeout(t._t); t._t = setTimeout(function(){ t.classList.remove('show'); }, 1800);
}
function api(path, opt){
  return fetch(path, Object.assign({cache:'no-store'}, opt || {})).then(function(r){
    if(!r.ok) throw new Error(r.status);
    return r.json();
  });
}

function setOnline(ok){
  $('#dot').classList.toggle('off', !ok);
  if(!ok) $('#state').textContent = '设备无响应';
}

function renderLive(j){
  S.live = j;
  $('#p').textContent     = fmt(j.p, 0);
  $('#v').textContent     = fmt(j.v, 1);
  $('#a').textContent     = fmt(j.a, 2);
  $('#pf').textContent    = fmt(j.pf, 2);
  $('#f').textContent     = fmt(j.f, 1);
  $('#e').textContent     = fmt(j.e, 2);
  $('#pmax').textContent  = fmt(j.pmax, 0);
  $('#today').textContent = fmt(j.today, 2);
  $('#cost').textContent  = fmt(j.cost, 2);
  $('#mkwh').textContent  = fmt(j.mkwh, 1);
  $('#mcost').textContent = fmt(j.mcost, 2);
  $('#rate').textContent  = fmt(j.rate, 4);
  renderTier(j);
  $('#meta').textContent  = (j.ip || '-') + ' · ' + Math.abs(j.rssi) + 'dBm';

  var s;
  if(j.alarm) s = '⚠ 报警：功率或电压超限';
  else if(!j.ok) s = '正在读取电表…';
  else if(j.n === 0) s = '串口无数据，请检查接线 / 从站地址';
  else s = '实时采集中 · 设备已成功读取 ' + j.n + ' 次' + (j.err ? '（失败 ' + j.err + '）' : '');
  $('#state').textContent = s;

  $('#fw').textContent = '固件 v' + (S.fw || '-') + ' · 推送成功 ' + (j.pok || 0) + ' 次' + (j.perr ? ' / 失败 ' + j.perr : '');

  S.spark.push(j.p || 0);
  if(S.spark.length > 120) S.spark.shift();
  drawSpark();
  if(S.hist) drawChart();
}

function renderTier(j){
  var t1 = j.t1 || 0, t2 = j.t2 || 0, k = j.mkwh || 0;
  $('#season').textContent = j.summer ? '夏季标准 · 5–10 月' : '非夏季标准 · 11–4 月';
  $('#segL1').textContent = '0–' + Math.round(t1);
  $('#segL2').textContent = Math.round(t1) + '–' + Math.round(t2);
  $('#segL3').textContent = Math.round(t2) + ' 以上';
  for(var i = 1; i <= 3; i++){
    $('#seg' + i).classList.toggle('on', j.tier === i);
  }
  var gap;
  if(j.tier === 1)      gap = '距第二档还差 ' + fmt(Math.max(t1 - k, 0), 1) + ' kWh';
  else if(j.tier === 2) gap = '距第三档还差 ' + fmt(Math.max(t2 - k, 0), 1) + ' kWh';
  else                  gap = '已在第三档';
  $('#gap').textContent = gap;
}

function drawSpark(){
  var cv = $('#spark');
  if(!cv) return;
  var dpr = window.devicePixelRatio || 1;
  var w = cv.clientWidth || 300, h = 56;
  cv.width = w * dpr; cv.height = h * dpr;
  var g = cv.getContext('2d');
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);
  var d = S.spark;
  if(d.length < 2) return;
  var mn = Math.min.apply(null, d), mx = Math.max.apply(null, d);
  var lo = Math.max(0, mn - Math.max((mx - mn) * 0.7, 4));
  var span = Math.max(mx - lo, 8);
  function ypos(v){ return h - 3 - ((v - lo) / span) * (h - 9); }
  var dx = w / (d.length - 1);
  g.beginPath();
  for(var i = 0; i < d.length; i++){
    var x = i * dx;
    if(i === 0) g.moveTo(x, ypos(d[i])); else g.lineTo(x, ypos(d[i]));
  }
  g.lineTo(w, h); g.lineTo(0, h); g.closePath();
  var grad = g.createLinearGradient(0, 0, 0, h);
  grad.addColorStop(0, 'rgba(245,165,36,.28)');
  grad.addColorStop(1, 'rgba(245,165,36,0)');
  g.fillStyle = grad; g.fill();
  g.beginPath();
  for(var k = 0; k < d.length; k++){
    var x2 = k * dx;
    if(k === 0) g.moveTo(x2, ypos(d[k])); else g.lineTo(x2, ypos(d[k]));
  }
  g.strokeStyle = '#f5a524'; g.lineWidth = 1.6; g.lineJoin = 'round'; g.stroke();
}

function labelFor(t, step, span, compact){
  var d = new Date(t * 1000);
  var md = (d.getMonth() + 1) + '/' + d.getDate();
  if(step >= 86400) return md;
  if(span >= 259200) return md;
  // 24h/48h：宽屏给 "12/6 02:00" 更清楚，窄屏退回 HH:MM 免得刻度互相压住
  if(span >= 86400) return compact ? (pad2(d.getHours()) + ':' + pad2(d.getMinutes()))
                                   : (md + ' ' + pad2(d.getHours()) + ':00');
  if(step >= 3600) return pad2(d.getHours()) + ':00';
  return pad2(d.getHours()) + ':' + pad2(d.getMinutes());
}

function drawChart(){
  var cv = $('#chart');
  if(!cv) return;
  var box = cv.parentElement;
  var dpr = window.devicePixelRatio || 1;
  var w = box.clientWidth || 320, h = 240;
  cv.width = w * dpr; cv.height = h * dpr;
  cv.style.width = w + 'px'; cv.style.height = h + 'px';
  var g = cv.getContext('2d');
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.clearRect(0, 0, w, h);

  var d = S.hist;
  if(!d || !d.v || !d.v.length){
    g.fillStyle = '#8a94a6';
    g.font = '13px sans-serif';
    g.textAlign = 'center';
    g.fillText('暂无数据，设备运行几分钟后会自动累积', w / 2, h / 2);
    $('#smax').textContent = $('#savg').textContent = $('#ssum').textContent = '--';
    $('#sunit').textContent = '';
    return;
  }

  var v = d.v, n = v.length;
  var isPower = (d.u === 'W');
  var padL = 48, padR = 12, padT = 14, padB = 26;
  var iw = w - padL - padR, ih = h - padT - padB;

  var mx = 0, sum = 0, cnt = 0;
  for(var i = 0; i < n; i++){
    if(v[i] > mx) mx = v[i];
    if(v[i] > 0){ sum += v[i]; cnt++; }
  }
  if(isPower && S.live && S.live.p > mx) mx = S.live.p;
  if(mx <= 0) mx = isPower ? 100 : 0.1;
  var top = mx * 1.18;

  g.strokeStyle = '#1f2833';
  g.lineWidth = 1;
  g.font = '10.5px -apple-system,sans-serif';
  g.textAlign = 'right';
  g.textBaseline = 'middle';
  for(var r = 0; r <= 4; r++){
    var yy = padT + (ih / 4) * r;
    g.beginPath(); g.moveTo(padL, yy); g.lineTo(padL + iw, yy); g.stroke();
    var val = top * (1 - r / 4);
    g.fillStyle = '#6b7686';
    g.fillText(isPower ? Math.round(val) : val.toFixed(2), padL - 8, yy);
  }

  g.textBaseline = 'top';
  var spanSec = d.step * Math.max(n, 1);
  // 数据点不足 2 个时（刚清空历史 / 新装设备），按"请求的时间窗口"铺刻度。
  // 否则 idx 恒为 0，所有刻度会挤在同一时刻，看着像坏了。
  var sparse  = n < 2;
  var RSPAN   = {'1h':3600,'6h':21600,'24h':86400,'48h':172800,
                 '7d':604800,'30d':2592000,'60d':5184000,'1y':31536000};
  var win     = RSPAN[d.r] || spanSec;
  // 用"请求窗口"兜底下限，否则 n=719 时 span=86280 会刚好掉到 24h 以下，
  // 文案格式随数据量抖动（短/长格式来回跳）
  var labSpan = sparse ? win : Math.max(spanSec, win);
  var compact = iw < 430;
  // 24h/48h 宽屏是 "12/6 02:00" 这种长格式
  var longLab = (!compact && labSpan >= 86400 && labSpan < 259200);
  // 按文案估算宽度算能放几个，避免阈值式判断（差几像素就从 5 个跳成 3 个）
  var labW    = (compact && !longLab) ? 34 : 58;
  var cap     = Math.floor(iw / (labW + 12)) + 1;
  var ticks   = Math.max(2, Math.min(longLab ? 4 : 5, cap));
  var nPts    = sparse ? ticks : n;
  var dt      = sparse ? win / (ticks - 1) : d.step;
  var tBase   = sparse ? (d.t0 + d.step - win) : d.t0;
  for(var t2 = 0; t2 < ticks; t2++){
    var idx = Math.round((nPts - 1) * t2 / (ticks - 1));
    var xx = padL + iw * (nPts <= 1 ? 0.5 : idx / (nPts - 1));
    g.fillStyle = '#6b7686';
    if(t2 === 0){ g.textAlign = 'left'; xx = padL; }
    else if(t2 === ticks - 1){ g.textAlign = 'right'; xx = padL + iw; }
    else { g.textAlign = 'center'; }
    g.fillText(labelFor(tBase + dt * idx, dt, labSpan, compact), xx, padT + ih + 7);
  }
  g.textAlign = 'center';

  if(isPower){
    var pts = [];
    for(var j = 0; j < n; j++){
      var px = padL + (n <= 1 ? iw / 2 : iw * j / (n - 1));
      var py = padT + ih - (v[j] / top) * ih;
      pts.push([px, py]);
    }
    g.beginPath();
    g.moveTo(pts[0][0], padT + ih);
    for(var a = 0; a < pts.length; a++) g.lineTo(pts[a][0], pts[a][1]);
    g.lineTo(pts[pts.length - 1][0], padT + ih);
    g.closePath();
    var gr = g.createLinearGradient(0, padT, 0, padT + ih);
    gr.addColorStop(0, 'rgba(245,165,36,.30)');
    gr.addColorStop(1, 'rgba(245,165,36,0)');
    g.fillStyle = gr; g.fill();

    g.beginPath();
    for(var b = 0; b < pts.length; b++){
      if(b === 0) g.moveTo(pts[b][0], pts[b][1]); else g.lineTo(pts[b][0], pts[b][1]);
    }
    g.strokeStyle = '#f5a524'; g.lineWidth = 1.8; g.lineJoin = 'round'; g.stroke();
  } else {
    var bw = Math.max(1.2, iw / n * 0.66);
    for(var m = 0; m < n; m++){
      var bx = padL + (n <= 1 ? iw / 2 : iw * m / (n - 1)) - bw / 2;
      var bh = (v[m] / top) * ih;
      if(bh < 0.6) continue;
      g.fillStyle = '#60a5fa';
      g.fillRect(bx, padT + ih - bh, bw, bh);
    }
  }

  var tot = 0, posN = 0;
  for(var q = 0; q < n; q++){ tot += v[q]; if(v[q] > 0) posN++; }
  $('#smax').textContent = isPower ? Math.round(mx) + ' W' : mx.toFixed(2) + ' kWh';
  $('#savg').textContent = isPower ? Math.round(sum / Math.max(cnt, 1)) + ' W'
                                   : (tot / Math.max(posN, 1)).toFixed(3) + ' kWh';
  if(isPower){
    $('#ssum').textContent = (tot * d.step / 3600 / 1000).toFixed(2) + ' kWh';
    $('#sunit').textContent = '按功率积分估算';
  } else {
    $('#ssum').textContent = tot.toFixed(2) + ' kWh';
    $('#sunit').textContent = '按 ' + (d.step >= 86400 ? '天' : (d.step >= 3600 ? Math.round(d.step / 3600) + ' 小时' : Math.round(d.step / 60) + ' 分钟')) + '聚合';
  }
}

function loadHist(){
  return api('/api/history?r=' + S.range).then(function(j){
    S.hist = j;
    drawChart();
  }).catch(function(){ S.hist = null; drawChart(); });
}

function loadConfig(){
  return api('/api/config').then(function(j){
    S.fw = j.fw || '';
  }).catch(function(){});
}

function loadNet(){
  api('/api/wifi').then(function(w){
    if (w.ap) {
      $('#apbanner').classList.add('show');
      $('#apssid').textContent = w.ssid;
    } else {
      $('#apbanner').classList.remove('show');
    }
  }).catch(function(){});
}

function poll(){
  api('/api/live').then(function(j){
    setOnline(true);
    renderLive(j);
  }).catch(function(){ setOnline(false); });
}

document.querySelectorAll('.tab').forEach(function(b){
  b.addEventListener('click', function(){
    document.querySelectorAll('.tab').forEach(function(x){ x.classList.remove('on'); });
    b.classList.add('on');
    S.range = b.getAttribute('data-r');
    loadHist();
  });
});

window.addEventListener('resize', function(){
  drawSpark();
  if(S.hist) drawChart();
});

loadConfig();
loadNet();
poll();
loadHist();
S.timer = setInterval(poll, 1000);
setInterval(function(){ if(S.hist) loadHist(); }, 60000);

document.addEventListener('visibilitychange', function(){
  if(document.hidden){
    clearInterval(S.timer); S.timer = null;
  } else if(!S.timer){
    poll(); S.timer = setInterval(poll, 1000);
  }
});
</script>
</body>
</html>
)UI";

// ============================================================
//  设置页（右上角齿轮进入，独立 URL：/setup）
// ============================================================
static const char SETUP_HTML[] PROGMEM = R"ST(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0b0e13">
<title>设置 · 电量计</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
:root{--bg:#0b0e13;--card:#151a22;--card2:#1c2330;--line:#232c38;
  --txt:#e7edf5;--dim:#8a94a6;--acc:#f5a524;--ok:#34d399;--bad:#f87171}
html,body{background:var(--bg);color:var(--txt)}
body{font:14px/1.55 -apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif;
  padding:16px;max-width:640px;margin:0 auto;-webkit-font-smoothing:antialiased}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:14px}
.brand{display:flex;align-items:center;gap:10px;font-size:15px;font-weight:500}
.back{display:inline-flex;align-items:center;justify-content:center;width:30px;height:30px;
  border-radius:9px;border:1px solid var(--line);background:var(--card2);color:var(--dim);
  text-decoration:none;font-size:15px;transition:.15s}
.back:hover{color:var(--acc)}
.meta{font-size:12px;color:var(--dim);font-variant-numeric:tabular-nums}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px}
.ttl{display:flex;align-items:center;justify-content:space-between;gap:10px;font-size:12.5px;
  color:var(--dim);margin-bottom:10px}
.frow{display:flex;align-items:center;gap:10px;margin-top:9px}
.frow label{flex:0 0 62px;font-size:12px;color:var(--dim)}
.fi{flex:1;min-width:0;background:var(--card2);border:1px solid var(--line);color:var(--txt);
  border-radius:9px;padding:8px 10px;font-family:inherit;font-size:12.5px;outline:none;transition:.15s}
.fi:focus{border-color:var(--acc)}
.fi::placeholder{color:#5a6474}
.row{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-top:14px;padding-top:14px;
  border-top:1px solid var(--line)}
.hint{font-size:11.5px;color:var(--dim)}
.spacer{flex:1}
.kv{display:flex;justify-content:space-between;align-items:center;padding:6px 0;font-size:12.5px;color:var(--dim)}
.kv b{color:var(--txt);font-weight:500;font-variant-numeric:tabular-nums}
.chk{display:inline-flex;align-items:center;gap:7px;font-size:12.5px;color:var(--dim);cursor:pointer}
.chk input{accent-color:var(--acc);width:15px;height:15px;cursor:pointer}
button{font-family:inherit;font-size:12.5px;padding:7px 14px;border-radius:9px;cursor:pointer;
  border:1px solid var(--line);background:var(--card2);color:var(--txt);transition:.15s}
button:hover{border-color:#33404f}
button.pri{background:var(--acc);border-color:var(--acc);color:#1a1206;font-weight:500}
button.danger{color:var(--bad)}
.foot{color:var(--dim);font-size:11.5px;text-align:center;margin:16px 0 6px}
#toast{position:fixed;left:50%;bottom:26px;transform:translate(-50%,20px);background:#222c3a;
  color:var(--txt);font-size:13px;padding:9px 18px;border-radius:10px;border:1px solid var(--line);
  opacity:0;pointer-events:none;transition:.25s}
#toast.show{opacity:1;transform:translate(-50%,0)}
</style>
</head>
<body>
<header>
  <div class="brand"><a class="back" href="/" aria-label="返回">&larr;</a><span>设置</span></div>
  <div class="meta" id="meta">--</div>
</header>

<div class="card">
  <div class="ttl"><span>WiFi</span><span id="wstate">--</span></div>
  <div class="frow"><label>名称</label><input class="fi" id="w_ssid" placeholder="家里 WiFi 的名称"></div>
  <div class="frow"><label>密码</label><input class="fi" id="w_pass" type="password" placeholder="留空则保持原密码"></div>
  <div class="row">
    <span class="hint" id="winfo">保存后设备会重启并重新连接</span>
    <span class="spacer"></span>
    <button class="pri" id="savewifi">保存并重启</button>
  </div>
</div>

<div class="card" style="margin-top:12px">
  <div class="ttl"><span>Home Assistant</span><span id="hastate">--</span></div>
  <div class="frow"><label>地址</label><input class="fi" id="ha_host" placeholder="192.168.1.10，留空则不推送"></div>
  <div class="frow"><label>端口</label><input class="fi" id="ha_port" placeholder="8123"></div>
  <div class="frow"><label>令牌</label><input class="fi" id="ha_tok" placeholder="长期访问令牌"></div>
  <div class="row">
    <span class="hint">在 HA「个人资料 &rarr; 安全 &rarr; 长期访问令牌」生成</span>
    <span class="spacer"></span>
    <button class="pri" id="saveha">保存</button>
  </div>
</div>

<div class="card" style="margin-top:12px">
  <div class="ttl"><span>电价</span><span id="season">--</span></div>
  <label class="chk"><input type="checkbox" id="extra"> 一户多人口（5 人及以上，各档基数每月 +100 kWh）</label>
</div>

<div class="card" style="margin-top:12px">
  <div class="ttl"><span>系统</span><span id="uptime">--</span></div>
  <div class="kv"><span>固件版本</span><b id="fw">--</b></div>
  <div class="kv"><span>本地存储</span><b id="fs">--</b></div>
  <div class="kv"><span>空闲内存</span><b id="heap">--</b></div>
  <div class="kv"><span>HA 推送</span><b id="push">--</b></div>
  <div class="kv"><span>PZEM 通信</span><b id="pzem">--</b></div>
  <div class="row">
    <span class="hint">清空后无法恢复</span>
    <span class="spacer"></span>
    <button class="danger" id="reset">清空历史数据</button>
  </div>
</div>

<div class="foot">ESP32-C3 + PZEM-004T v3.0</div>
<div id="toast"></div>

<script>
var $ = function(s){ return document.querySelector(s); };
var FORM = {'Content-Type':'application/x-www-form-urlencoded'};

function api(p, o){
  return fetch(p, Object.assign({cache:'no-store'}, o || {})).then(function(r){
    if(!r.ok) throw new Error(r.status);
    return r.json();
  });
}
function toast(m){
  var t = $('#toast'); t.textContent = m; t.classList.add('show');
  clearTimeout(t._t); t._t = setTimeout(function(){ t.classList.remove('show'); }, 1800);
}
function q(o){
  var a = [];
  for(var k in o){
    if(o[k] !== undefined && o[k] !== null) a.push(k + '=' + encodeURIComponent(o[k]));
  }
  return a.join('&');
}

function loadWifi(){
  api('/api/wifi').then(function(w){
    $('#wstate').textContent = w.ap ? '配网模式' : ('已连 ' + (w.ssid || '—'));
    $('#meta').textContent = w.ip + (w.rssi ? ' · ' + w.rssi + ' dBm' : '');
    if(w.saved) $('#w_ssid').value = w.saved;
    if(w.ap) $('#winfo').textContent = '当前是配网热点，填好 WiFi 后保存';
  }).catch(function(){});
}

function loadHa(){
  api('/api/ha').then(function(h){
    if(h.host) $('#ha_host').value = h.host;
    if(h.port) $('#ha_port').value = h.port;
    $('#ha_tok').placeholder = h.hasToken ? '已配置，留空则保持不变' : '长期访问令牌，留空则不推送';
    $('#hastate').textContent = h.hasToken ? ('已推送 ' + (h.ok || 0) + ' 次') : '未配置';
  }).catch(function(){});
}

function loadSys(){
  api('/api/config').then(function(c){
    $('#fw').textContent = 'v' + (c.fw || '-');
    $('#extra').checked = (c.extra || 0) > 0;
    $('#fs').textContent = Math.round((c.fsUsed || 0) / 1024 * 10) / 10 + ' KB / '
                         + Math.round((c.fsTotal || 0) / 1024) + ' KB';
  }).catch(function(){});
  api('/api/live').then(function(j){
    $('#season').textContent = j.summer ? '夏季标准 · 5–10 月' : '非夏季标准 · 11–4 月';
    $('#uptime').textContent = '运行 ' + Math.floor((j.up || 0) / 60) + ' 分钟';
    $('#heap').textContent = Math.round((j.heap || 0) / 1024) + ' KB';
    $('#push').textContent = (j.pok || 0) + ' 次' + (j.perr ? ' / 失败 ' + j.perr : '');
    $('#pzem').textContent = j.ok ? ('正常 · ' + (j.n || 0) + ' 次') : '无数据';
  }).catch(function(){});
}

$('#savewifi').addEventListener('click', function(){
  var ssid = $('#w_ssid').value.trim();
  if(!ssid) { toast('请填写 WiFi 名称'); return; }
  toast('已保存，设备正在重启…');
  fetch('/api/wifi', {method:'POST', headers:FORM, body:q({ssid:ssid, pass:$('#w_pass').value})})
    .catch(function(){});
  setTimeout(function(){ location.href = '/'; }, 2500);
});

$('#saveha').addEventListener('click', function(){
  api('/api/ha', {
    method:'POST', headers:FORM,
    body: q({host:$('#ha_host').value.trim(), port:$('#ha_port').value.trim(), token:$('#ha_tok').value.trim()})
  }).then(function(){
    toast('已保存');
    $('#ha_tok').value = '';
    loadHa();
  }).catch(function(){ toast('保存失败'); });
});

$('#extra').addEventListener('change', function(){
  var v = this.checked ? 100 : 0;
  api('/api/config', {method:'POST', headers:FORM, body:'extra=' + v})
    .then(function(){ toast(v ? '已按一户多人口计算' : '已恢复普通阶梯基数'); })
    .catch(function(){ toast('保存失败'); });
});

$('#reset').addEventListener('click', function(){
  if(!confirm('确定清空设备上保存的全部历史数据？此操作不可恢复。')) return;
  api('/api/reset', {method:'POST'})
    .then(function(){ toast('已清空'); })
    .catch(function(){ toast('操作失败'); });
});

loadWifi(); loadHa(); loadSys();
</script>
</body>
</html>
)ST";
