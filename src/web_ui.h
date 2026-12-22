#pragma once

#include <Arduino.h>

static const char AQBH_FAVICON_SVG[] PROGMEM = R"rawliteral(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
  <defs>
    <radialGradient id="g" cx="50%" cy="50%" r="50%">
      <stop offset="0%" stop-color="#000000"/>
      <stop offset="52%" stop-color="#05050a"/>
      <stop offset="68%" stop-color="#7c3aed"/>
      <stop offset="84%" stop-color="#06b6d4"/>
      <stop offset="100%" stop-color="#06b6d4" stop-opacity="0"/>
    </radialGradient>
    <linearGradient id="r" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="#a855f7"/>
      <stop offset="50%" stop-color="#38bdf8"/>
      <stop offset="100%" stop-color="#f43f5e"/>
    </linearGradient>
  </defs>
  <rect width="64" height="64" rx="16" fill="#07090f"/>
  <circle cx="32" cy="32" r="28" fill="url(#g)"/>
  <ellipse cx="32" cy="32" rx="26" ry="9" transform="rotate(-24 32 32)" fill="none" stroke="url(#r)" stroke-width="2.6" stroke-linecap="round"/>
  <circle cx="32" cy="32" r="11.5" fill="#030408" stroke="#a855f7" stroke-opacity="0.65" stroke-width="1.2"/>
  <circle cx="51" cy="21" r="2.6" fill="#38bdf8"/>
</svg>)rawliteral";

static const char WEB_UI_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>aQBH — ads Quantum Black Hole</title>
<link rel="icon" type="image/svg+xml" href="/favicon.svg">
<style>
:root{
  --bg:#07090f;--surface:rgba(17,22,35,.78);--surface-solid:#111623;
  --border:rgba(148,163,184,.14);--border-hi:rgba(168,85,247,.42);
  --text:#f1f5f9;--muted:#94a3b8;--dim:#64748b;
  --violet:#a855f7;--cyan:#22d3ee;--emerald:#34d399;--rose:#fb7185;--amber:#fbbf24;
  --radius:16px;
}
*{box-sizing:border-box;margin:0;padding:0}
body{
  font-family:-apple-system,BlinkMacSystemFont,"Inter","Segoe UI",Roboto,sans-serif;
  background:
    radial-gradient(900px 500px at 12% -10%, rgba(124,58,237,.18), transparent 60%),
    radial-gradient(700px 450px at 92% 0%, rgba(6,182,212,.14), transparent 55%),
    var(--bg);
  color:var(--text);line-height:1.5;min-height:100vh;padding:20px 16px 48px;
}
.wrap{max-width:1160px;margin:0 auto}
header{
  display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:14px;
  padding:14px 18px;margin-bottom:18px;
  background:var(--surface);backdrop-filter:blur(14px);-webkit-backdrop-filter:blur(14px);
  border:1px solid var(--border);border-radius:var(--radius);
  box-shadow:0 10px 30px rgba(0,0,0,.35);
}
.brand{display:flex;align-items:center;gap:13px}
.logo{
  width:42px;height:42px;border-radius:12px;flex-shrink:0;
  background:#07090f;border:1px solid rgba(168,85,247,.35);
  display:flex;align-items:center;justify-content:center;
  box-shadow:0 0 22px rgba(168,85,247,.28);
}
.brand h1{
  font-size:20px;font-weight:800;letter-spacing:-.02em;display:inline-flex;align-items:center;gap:8px;
  background:linear-gradient(135deg,#f8fafc 10%,#c084fc 60%,#38bdf8 100%);
  -webkit-background-clip:text;-webkit-text-fill-color:transparent;
}
.hw-pill{
  display:inline-flex;align-items:center;padding:2px 8px;border-radius:999px;
  font-size:10.5px;font-weight:700;letter-spacing:.04em;text-transform:uppercase;
  background:rgba(34,211,238,.12);color:#67e8f9;border:1px solid rgba(34,211,238,.32);
  -webkit-text-fill-color:#67e8f9;vertical-align:middle;
}
.brand .sub{color:var(--muted);font-size:12px;display:block;margin-top:2px}
.controls{display:flex;flex-wrap:wrap;align-items:center;gap:8px}
.status-pill{
  display:inline-flex;align-items:center;gap:8px;padding:7px 13px;border-radius:999px;
  font-size:12.5px;font-weight:700;letter-spacing:.01em;
  background:rgba(15,23,42,.85);border:1px solid var(--border);
}
.dot{width:9px;height:9px;border-radius:50%;background:var(--emerald);box-shadow:0 0 10px var(--emerald)}
.dot.off{background:var(--rose);box-shadow:0 0 10px var(--rose)}
.dot.pause{background:var(--amber);box-shadow:0 0 10px var(--amber)}
.nav{
  display:inline-flex;gap:6px;padding:5px;margin-bottom:18px;flex-wrap:wrap;
  background:var(--surface);border:1px solid var(--border);border-radius:14px;
  backdrop-filter:blur(12px);
}
.nav button{
  background:transparent;color:var(--muted);border:1px solid transparent;
  padding:8px 16px;border-radius:10px;cursor:pointer;font-weight:600;font-size:13px;
  transition:all .16s ease;
}
.nav button:hover{color:var(--text);background:rgba(255,255,255,.04)}
.nav button.active{
  color:#fff;
  background:linear-gradient(135deg,rgba(124,58,237,.35),rgba(6,182,212,.25));
  border-color:var(--border-hi);box-shadow:0 2px 12px rgba(124,58,237,.22);
}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(215px,1fr));gap:14px;margin-bottom:16px}
.card{
  background:var(--surface);backdrop-filter:blur(12px);-webkit-backdrop-filter:blur(12px);
  border:1px solid var(--border);border-radius:var(--radius);padding:18px;
  transition:border-color .18s ease, transform .18s ease;
}
.card:hover{border-color:rgba(148,163,184,.26)}
.kpi-label{color:var(--muted);font-size:11.5px;font-weight:700;text-transform:uppercase;letter-spacing:.07em}
.kpi-val{font-size:30px;font-weight:800;margin-top:6px;font-variant-numeric:tabular-nums;letter-spacing:-.02em}
.kpi-sub{color:var(--dim);font-size:12px;margin-top:4px}
.bar-track{height:6px;background:rgba(148,163,184,.14);border-radius:999px;overflow:hidden;margin-top:10px}
.bar-fill{height:100%;width:0%;border-radius:999px;background:linear-gradient(90deg,var(--violet),var(--cyan));transition:width .4s ease}
.c-cyan{color:var(--cyan)}.c-rose{color:var(--rose)}.c-emerald{color:var(--emerald)}.c-violet{color:var(--violet)}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.btn{
  background:rgba(30,41,59,.85);color:var(--text);border:1px solid var(--border);
  padding:8px 13px;border-radius:10px;cursor:pointer;font-size:12.5px;font-weight:600;
  transition:all .15s ease;
}
.btn:hover{border-color:var(--cyan);background:rgba(30,41,59,1);transform:translateY(-1px)}
.btn:active{transform:translateY(0)}
.btn-primary{background:linear-gradient(135deg,#7c3aed,#0891b2);border-color:rgba(168,85,247,.5);color:#fff}
.btn-primary:hover{filter:brightness(1.1);border-color:#c084fc}
.btn-danger{background:rgba(225,29,72,.18);border-color:rgba(251,113,133,.4);color:#fda4af}
.btn-danger:hover{background:rgba(225,29,72,.32);border-color:var(--rose)}
.btn-warn{background:rgba(217,119,6,.16);border-color:rgba(251,191,36,.38);color:#fde68a}
.btn-warn:hover{background:rgba(217,119,6,.28);border-color:var(--amber)}
.btn-success{background:rgba(16,185,129,.18);border-color:rgba(52,211,153,.4);color:#6ee7b7}
.btn-success:hover{background:rgba(16,185,129,.3);border-color:var(--emerald)}
.btn-sm{padding:5px 10px;font-size:11.5px;border-radius:8px}
.two-col{display:grid;grid-template-columns:repeat(auto-fit,minmax(330px,1fr));gap:14px;margin-bottom:16px}
h2{font-size:15px;font-weight:700;margin-bottom:12px;display:flex;justify-content:space-between;align-items:center;gap:8px;color:#f8fafc}
table{width:100%;border-collapse:collapse;font-size:13px}
th,td{text-align:left;padding:9px 8px;border-bottom:1px solid rgba(148,163,184,.1);word-break:break-all}
th{color:var(--dim);font-weight:700;font-size:11px;text-transform:uppercase;letter-spacing:.05em}
tbody tr:hover{background:rgba(255,255,255,.025)}
.mono{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:12.5px}
.badge{display:inline-flex;align-items:center;padding:2px 8px;border-radius:999px;font-size:11px;font-weight:700;letter-spacing:.02em}
.b-blk{background:rgba(251,113,133,.16);color:#fda4af;border:1px solid rgba(251,113,133,.25)}
.b-ok{background:rgba(52,211,153,.14);color:#6ee7b7;border:1px solid rgba(52,211,153,.24)}
.b-alw{background:rgba(34,211,238,.15);color:#67e8f9;border:1px solid rgba(34,211,238,.25)}
.b-pau{background:rgba(251,191,36,.15);color:#fde68a;border:1px solid rgba(251,191,36,.25)}
input,select{
  background:rgba(7,9,15,.85);color:var(--text);border:1px solid var(--border);
  border-radius:10px;padding:9px 12px;font-size:13px;width:100%;outline:none;
  transition:border-color .15s ease;
}
input:focus,select:focus{border-color:var(--violet)}
label{display:block;font-size:12px;color:var(--muted);margin-bottom:5px;margin-top:12px;font-weight:600}
.hidden{display:none!important}
.banner{
  background:linear-gradient(135deg,rgba(245,158,11,.15),rgba(124,58,237,.14));
  border:1px solid rgba(251,191,36,.42);color:#fde68a;
  padding:13px 16px;border-radius:14px;margin-bottom:16px;font-size:13px;
}
.toast{
  position:fixed;bottom:20px;right:20px;z-index:99;
  background:linear-gradient(135deg,#7c3aed,#0891b2);color:#fff;
  padding:11px 18px;border-radius:12px;font-size:13px;font-weight:600;
  box-shadow:0 12px 30px rgba(0,0,0,.45);
  opacity:0;transform:translateY(8px);pointer-events:none;transition:all .2s ease;
}
.toast.show{opacity:1;transform:translateY(0)}
.list-item{
  display:flex;justify-content:space-between;align-items:center;gap:8px;
  padding:8px 4px;border-bottom:1px solid rgba(148,163,184,.1);
}
.empty{color:var(--dim);font-size:13px;padding:10px 0}
.pause-group{display:flex;flex-wrap:wrap;gap:6px}
@media(max-width:640px){
  header{padding:12px 14px}
  .kpi-val{font-size:24px}
}
</style>
</head>
<body>
<div class="wrap">
<header>
  <div class="brand">
    <div class="logo" aria-hidden="true">
      <svg viewBox="0 0 64 64" width="32" height="32">
        <defs>
          <radialGradient id="hg" cx="50%" cy="50%" r="50%">
            <stop offset="0%" stop-color="#000"/>
            <stop offset="56%" stop-color="#05050a"/>
            <stop offset="72%" stop-color="#7c3aed"/>
            <stop offset="88%" stop-color="#22d3ee"/>
            <stop offset="100%" stop-color="#22d3ee" stop-opacity="0"/>
          </radialGradient>
          <linearGradient id="hr" x1="0%" y1="0%" x2="100%" y2="100%">
            <stop offset="0%" stop-color="#c084fc"/>
            <stop offset="50%" stop-color="#38bdf8"/>
            <stop offset="100%" stop-color="#fb7185"/>
          </linearGradient>
        </defs>
        <circle cx="32" cy="32" r="28" fill="url(#hg)"/>
        <ellipse cx="32" cy="32" rx="26" ry="9" transform="rotate(-24 32 32)" fill="none" stroke="url(#hr)" stroke-width="2.8" stroke-linecap="round"/>
        <circle cx="32" cy="32" r="11" fill="#030408"/>
        <circle cx="51" cy="21" r="2.6" fill="#38bdf8"/>
      </svg>
    </div>
    <div>
      <div class="row" style="gap:8px"><h1>aQBH</h1><span class="hw-pill" id="hdr-hw">ESP32</span></div>
      <span class="sub" id="hdr-sub">ads Quantum Black Hole</span>
    </div>
  </div>
  <div class="controls">
    <span class="status-pill"><span class="dot" id="st-dot"></span><span id="st-text">Connecting...</span></span>
    <div class="pause-group">
      <button class="btn btn-sm btn-success hidden" id="btn-resume" onclick="setBlocking(1)">Resume</button>
      <button class="btn btn-sm btn-warn" id="btn-p5" onclick="pauseFor(5)">Pause 5m</button>
      <button class="btn btn-sm btn-warn" id="btn-p30" onclick="pauseFor(30)">Pause 30m</button>
      <button class="btn btn-sm btn-danger" id="btn-pinf" onclick="setBlocking(0)">Pause Indefinitely</button>
    </div>
  </div>
</header>

<div id="ap-banner" class="banner hidden">
  <strong>Setup Mode Active (AP: aQBH-Setup)</strong> — Connect aQBH to your Wi-Fi in <strong>Settings &amp; Wi-Fi</strong> below, then point your router or device DNS to aQBH's IP address.
</div>

<nav class="nav">
  <button class="active" onclick="showTab('dash',this)">Dashboard</button>
  <button onclick="showTab('log',this)">Query Log</button>
  <button onclick="showTab('lists',this)">Allow / Block Lists</button>
  <button onclick="showTab('settings',this)">Settings &amp; Wi-Fi</button>
</nav>

<section id="tab-dash">
  <div class="grid">
    <div class="card">
      <div class="kpi-label">Total Queries</div>
      <div class="kpi-val c-cyan" id="k-total">0</div>
      <div class="kpi-sub" id="k-fwd">0 forwarded</div>
    </div>
    <div class="card">
      <div class="kpi-label">Ads Vaporized</div>
      <div class="kpi-val c-rose" id="k-blocked">0</div>
      <div class="kpi-sub" id="k-to">0 upstream timeouts</div>
    </div>
    <div class="card">
      <div class="kpi-label">Blackhole Ratio</div>
      <div class="kpi-val c-violet" id="k-pct">0.0%</div>
      <div class="bar-track"><div class="bar-fill" id="k-bar"></div></div>
      <div class="kpi-sub" id="k-mode">NULL IP mode</div>
    </div>
    <div class="card">
      <div class="kpi-label">Event Horizon List</div>
      <div class="kpi-val c-emerald" id="k-list">0</div>
      <div class="kpi-sub" id="k-sys">Free RAM: --</div>
    </div>
  </div>
  <div class="two-col">
    <div class="card">
      <h2>Top Blocked Domains</h2>
      <table><thead><tr><th>Domain</th><th style="width:74px">Hits</th></tr></thead><tbody id="tb-domains"></tbody></table>
    </div>
    <div class="card">
      <h2>Top Clients</h2>
      <table><thead><tr><th>Client IP</th><th style="width:74px">Queries</th><th style="width:74px">Blocked</th></tr></thead><tbody id="tb-clients"></tbody></table>
    </div>
  </div>
</section>

<section id="tab-log" class="hidden">
  <div class="card">
    <h2>
      <span>Recent DNS Queries</span>
      <span class="row">
        <input id="q-filter" placeholder="Filter domain or client..." oninput="renderQueries()" style="width:210px;padding:6px 10px;font-size:12px">
        <button class="btn btn-sm" onclick="loadQueries()">Refresh</button>
      </span>
    </h2>
    <div style="overflow-x:auto">
      <table>
        <thead><tr><th>Age</th><th>Client</th><th>Type</th><th>Domain</th><th>Status</th><th>Action</th></tr></thead>
        <tbody id="tb-log"></tbody>
      </table>
    </div>
  </div>
</section>

<section id="tab-lists" class="hidden">
  <div class="two-col">
    <div class="card">
      <h2>Custom Blocklist</h2>
      <div class="row" style="margin-bottom:12px">
        <input id="in-block" placeholder="ads.example.com" style="flex:1" onkeydown="if(event.key==='Enter')addList('block')">
        <button class="btn btn-danger" onclick="addList('block')">Block</button>
      </div>
      <div id="list-block"></div>
    </div>
    <div class="card">
      <h2>Custom Allowlist (Whitelist)</h2>
      <div class="row" style="margin-bottom:12px">
        <input id="in-allow" placeholder="safe.example.com" style="flex:1" onkeydown="if(event.key==='Enter')addList('allow')">
        <button class="btn btn-success" onclick="addList('allow')">Allow</button>
      </div>
      <div id="list-allow"></div>
    </div>
  </div>
</section>

<section id="tab-settings" class="hidden">
  <div class="two-col">
    <div class="card">
      <h2>Wi-Fi &amp; Network</h2>
      <label>Wi-Fi SSID</label>
      <div class="row">
        <input id="s-ssid" placeholder="Your Wi-Fi Name" style="flex:1">
        <button class="btn" onclick="scanWifi()">Scan</button>
      </div>
      <div id="wifi-scan-res" style="margin-top:8px"></div>
      <label>Wi-Fi Password</label>
      <input id="s-pass" type="password" placeholder="Leave blank to keep existing">
      <label style="display:flex;align-items:center;gap:8px;cursor:pointer;margin-top:14px">
        <input id="s-static" type="checkbox" style="width:auto">Use Static IP (recommended for DNS server)
      </label>
      <label>Static IP</label><input id="s-ip" placeholder="192.168.1.53">
      <label>Gateway (Router IP)</label><input id="s-gw" placeholder="192.168.1.1">
      <label>Subnet Mask</label><input id="s-mk" placeholder="255.255.255.0">
    </div>
    <div class="card">
      <h2>DNS &amp; System</h2>
      <label>Primary Upstream DNS</label>
      <input id="s-up1" placeholder="1.1.1.1">
      <label>Secondary Upstream DNS</label>
      <input id="s-up2" placeholder="9.9.9.9">
      <label>Blocking Response Mode</label>
      <select id="s-bmode">
        <option value="0">NULL IP (0.0.0.0 / ::) — Recommended</option>
        <option value="1">NXDOMAIN</option>
      </select>
      <div class="row" style="margin-top:20px">
        <button class="btn btn-primary" onclick="saveSettings()">Save &amp; Reboot</button>
        <button class="btn" onclick="resetStats()">Reset Stats</button>
        <button class="btn btn-danger" onclick="rebootEsp()">Reboot</button>
      </div>
    </div>
  </div>
  <div class="card">
    <h2>Web Flash / Over-the-Air (OTA) Update</h2>
    <div class="two-col" style="margin-bottom:0">
      <div>
        <label style="margin-top:0">Firmware Image (<span class="mono">firmware.bin</span>)</label>
        <div class="row" style="margin-top:6px">
          <input id="ota-fw-file" type="file" accept=".bin" style="flex:1">
          <button class="btn btn-primary" id="btn-ota-fw" onclick="uploadOta('firmware')">Flash Firmware</button>
        </div>
        <div class="kpi-sub">Upload the matching <span class="mono">.pio/build/&lt;env&gt;/firmware.bin</span> for <strong id="ota-hw-hint">this ESP32</strong>.</div>
      </div>
      <div>
        <label style="margin-top:0">Ad Blocklist Binary (<span class="mono">blocklist.bin</span>)</label>
        <div class="row" style="margin-top:6px">
          <input id="ota-bl-file" type="file" accept=".bin" style="flex:1">
          <button class="btn btn-success" id="btn-ota-bl" onclick="uploadOta('blocklist')">Flash Blocklist</button>
        </div>
        <div class="kpi-sub">Upload a compiled <span class="mono">EHBL</span> binary from <span class="mono">tools/build_blocklist.py</span> (max 1,088 KB).</div>
      </div>
    </div>
    <div id="ota-prog-wrap" class="hidden" style="margin-top:14px">
      <div class="row" style="justify-content:space-between;font-size:12px;color:var(--muted)">
        <span id="ota-status">Uploading...</span>
        <span class="mono" id="ota-pct">0%</span>
      </div>
      <div class="bar-track"><div class="bar-fill" id="ota-bar"></div></div>
    </div>
  </div>
</section>
</div>

<div id="toast" class="toast"></div>

<script>
let lastStats={}, cachedQueries=[];
function toast(m){const t=document.getElementById('toast');t.textContent=m;t.classList.add('show');clearTimeout(t._tm);t._tm=setTimeout(()=>t.classList.remove('show'),2600);}
function esc(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));}
function fmtUptime(s){const d=Math.floor(s/86400),h=Math.floor((s%86400)/3600),m=Math.floor((s%3600)/60);return (d?d+'d ':'')+(h?h+'h ':'')+m+'m '+(s%60)+'s';}
function fmtRem(s){const m=Math.floor(s/60),r=s%60;return m>0?(m+'m '+r+'s'):(r+'s');}

function showTab(id,btn){
  ['dash','log','lists','settings'].forEach(t=>document.getElementById('tab-'+t).classList.toggle('hidden',t!==id));
  document.querySelectorAll('.nav button').forEach(b=>b.classList.remove('active'));
  if(btn) btn.classList.add('active');
  if(id==='log') loadQueries();
  if(id==='lists') loadLists();
  if(id==='settings') loadSettings();
}

async function loadStats(){
  try{
    const r=await fetch('/api/stats');
    const d=await r.json();
    lastStats=d;
    document.getElementById('k-total').textContent=d.total.toLocaleString();
    document.getElementById('k-blocked').textContent=d.blocked.toLocaleString();
    document.getElementById('k-fwd').textContent=d.forwarded.toLocaleString()+' forwarded';
    document.getElementById('k-to').textContent=d.timeouts+' upstream timeouts';
    document.getElementById('k-pct').textContent=d.percent.toFixed(1)+'%';
    document.getElementById('k-bar').style.width=Math.min(100,Math.max(0,d.percent))+'%';
    document.getElementById('k-mode').textContent=d.blocking_mode===1?'NXDOMAIN mode':'NULL IP (0.0.0.0) mode';
    document.getElementById('k-list').textContent=d.blocklist_count.toLocaleString();
    document.getElementById('k-sys').textContent='RAM: '+Math.round(d.free_heap/1024)+' KB free • Up '+fmtUptime(d.uptime_sec);
    if(d.hardware){
      document.getElementById('hdr-hw').textContent=d.hardware;
      document.getElementById('ota-hw-hint').textContent=d.hardware;
    }
    document.getElementById('hdr-sub').textContent='ads Quantum Black Hole • '+d.ip+' • '+d.ssid+(d.ap_mode?'':' ('+d.rssi+' dBm)');
    document.getElementById('ap-banner').classList.toggle('hidden',!d.ap_mode);

    const dot=document.getElementById('st-dot'), txt=document.getElementById('st-text');
    const isPausedTimer=!d.blocking_active && d.pause_remaining_sec>0;
    const isPausedIndef=!d.blocking_active && !d.blocking_enabled;
    dot.className='dot'+(d.ap_mode||isPausedTimer?' pause':(d.blocking_active?'':' off'));

    if(d.ap_mode){txt.textContent='Setup AP Mode';}
    else if(d.blocking_active){txt.textContent='Blocking Active';}
    else if(isPausedTimer){txt.textContent='Paused ('+fmtRem(d.pause_remaining_sec)+')';}
    else{txt.textContent='Paused Indefinitely';}

    document.getElementById('btn-resume').classList.toggle('hidden', d.blocking_active || d.ap_mode);
    document.getElementById('btn-pinf').classList.toggle('hidden', isPausedIndef || d.ap_mode);
    document.getElementById('btn-p5').classList.toggle('hidden', d.ap_mode);
    document.getElementById('btn-p30').classList.toggle('hidden', d.ap_mode);

    const tbD=document.getElementById('tb-domains');
    tbD.innerHTML=d.top_blocked.length?d.top_blocked.map(x=>`<tr><td class="mono">${esc(x.domain)}</td><td>${x.count}</td></tr>`).join(''):'<tr><td colspan="2" class="empty">No blocked queries yet</td></tr>';
    const tbC=document.getElementById('tb-clients');
    tbC.innerHTML=d.top_clients.length?d.top_clients.map(x=>`<tr><td class="mono">${esc(x.ip)}</td><td>${x.count}</td><td>${x.blocked}</td></tr>`).join(''):'<tr><td colspan="3" class="empty">No clients yet</td></tr>';
  }catch(e){}
}

async function loadQueries(){
  const r=await fetch('/api/queries');
  const d=await r.json();
  cachedQueries=d.queries||[];
  renderQueries();
}
function renderQueries(){
  const qf=(document.getElementById('q-filter').value||'').trim().toLowerCase();
  const rows=qf?cachedQueries.filter(q=>q.domain.toLowerCase().includes(qf)||q.client.includes(qf)):cachedQueries;
  const tb=document.getElementById('tb-log');
  tb.innerHTML=rows.length?rows.map(q=>{
    const blk=q.status.startsWith('blocked');
    const cls=blk?'b-blk':(q.status==='allowed_custom'?'b-alw':(q.status==='paused'?'b-pau':'b-ok'));
    const act=blk?`<button class="btn btn-sm btn-success" onclick="quickList('allow','${esc(q.domain)}')">Allow</button>`
                 :`<button class="btn btn-sm btn-danger" onclick="quickList('block','${esc(q.domain)}')">Block</button>`;
    return `<tr><td class="mono">${q.age}s</td><td class="mono">${esc(q.client)}</td><td class="mono">${esc(q.type)}</td><td class="mono">${esc(q.domain)}</td><td><span class="badge ${cls}">${esc(q.status)}</span></td><td>${act}</td></tr>`;
  }).join(''):'<tr><td colspan="6" class="empty">No matching DNS queries</td></tr>';
}

async function setBlocking(en){
  await fetch('/api/toggle',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'enabled='+en});
  toast(en?'Blocking resumed':'Blocking paused indefinitely');
  loadStats();
}
async function pauseFor(mins){
  await fetch('/api/toggle',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'minutes='+mins});
  toast('Blocking paused for '+mins+' min');
  loadStats();
}

async function loadLists(){
  const r=await fetch('/api/lists');
  const d=await r.json();
  document.getElementById('list-block').innerHTML=d.block.length?d.block.map(x=>`<div class="list-item"><span class="mono">${esc(x)}</span><button class="btn btn-sm" onclick="remList('block','${esc(x)}')">Remove</button></div>`).join(''):'<div class="empty">No custom blocked domains</div>';
  document.getElementById('list-allow').innerHTML=d.allow.length?d.allow.map(x=>`<div class="list-item"><span class="mono">${esc(x)}</span><button class="btn btn-sm" onclick="remList('allow','${esc(x)}')">Remove</button></div>`).join(''):'<div class="empty">No custom allowed domains</div>';
}
async function addList(kind){
  const el=document.getElementById(kind==='block'?'in-block':'in-allow');
  const dom=el.value.trim(); if(!dom) return;
  await fetch('/api/lists/add',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'kind='+kind+'&domain='+encodeURIComponent(dom)});
  el.value=''; toast('Added to '+kind+'list'); loadLists();
}
async function quickList(kind,dom){
  await fetch('/api/lists/add',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'kind='+kind+'&domain='+encodeURIComponent(dom)});
  toast('Added '+dom+' to '+kind+'list');
}
async function remList(kind,dom){
  await fetch('/api/lists/remove',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'kind='+kind+'&domain='+encodeURIComponent(dom)});
  toast('Removed '+dom); loadLists();
}

async function loadSettings(){
  const r=await fetch('/api/settings');
  const d=await r.json();
  document.getElementById('s-ssid').value=d.ssid||'';
  document.getElementById('s-pass').value='';
  document.getElementById('s-static').checked=!!d.use_static;
  document.getElementById('s-ip').value=d.static_ip||'192.168.1.53';
  document.getElementById('s-gw').value=d.static_gw||'192.168.1.1';
  document.getElementById('s-mk').value=d.static_mk||'255.255.255.0';
  document.getElementById('s-up1').value=d.upstream1||'1.1.1.1';
  document.getElementById('s-up2').value=d.upstream2||'9.9.9.9';
  document.getElementById('s-bmode').value=String(d.blocking_mode||0);
}
async function scanWifi(){
  const el=document.getElementById('wifi-scan-res');
  el.innerHTML='<span class="empty">Scanning nearby Wi-Fi...</span>';
  const r=await fetch('/api/wifi/scan');
  const d=await r.json();
  el.innerHTML=d.networks.map(n=>`<button class="btn btn-sm" style="margin:2px" onclick="document.getElementById('s-ssid').value='${esc(n.ssid)}'">${esc(n.ssid)} (${n.rssi} dBm)</button>`).join('')||'<span class="empty">No networks found</span>';
}
async function saveSettings(){
  const body=new URLSearchParams({
    ssid:document.getElementById('s-ssid').value.trim(),
    pass:document.getElementById('s-pass').value,
    use_static:document.getElementById('s-static').checked?'1':'0',
    static_ip:document.getElementById('s-ip').value.trim(),
    static_gw:document.getElementById('s-gw').value.trim(),
    static_mk:document.getElementById('s-mk').value.trim(),
    upstream1:document.getElementById('s-up1').value.trim(),
    upstream2:document.getElementById('s-up2').value.trim(),
    blocking_mode:document.getElementById('s-bmode').value
  });
  await fetch('/api/settings',{method:'POST',body});
  toast('Settings saved — rebooting aQBH...');
}
async function resetStats(){
  await fetch('/api/stats/reset',{method:'POST'});
  toast('Stats reset'); loadStats();
}
async function rebootEsp(){
  await fetch('/api/reboot',{method:'POST'});
  toast('Rebooting aQBH...');
}
function uploadOta(kind){
  const input=document.getElementById(kind==='firmware'?'ota-fw-file':'ota-bl-file');
  const file=input.files&&input.files[0];
  if(!file){toast('Select a .bin file first');return;}
  const wrap=document.getElementById('ota-prog-wrap');
  const bar=document.getElementById('ota-bar');
  const pct=document.getElementById('ota-pct');
  const st=document.getElementById('ota-status');
  wrap.classList.remove('hidden');
  bar.style.width='0%';pct.textContent='0%';
  st.textContent='Flashing '+kind+' ('+file.name+')...';

  const xhr=new XMLHttpRequest();
  xhr.open('POST','/api/ota/'+kind,true);
  xhr.upload.onprogress=e=>{
    if(e.lengthComputable){
      const p=Math.round((e.loaded/e.total)*100);
      bar.style.width=p+'%';pct.textContent=p+'%';
      if(p>=100) st.textContent='Verifying & writing flash...';
    }
  };
  xhr.onload=()=>{
    try{
      const r=JSON.parse(xhr.responseText);
      if(xhr.status===200&&r.ok){
        bar.style.width='100%';pct.textContent='100%';
        st.textContent='Flash complete! Rebooting aQBH...';
        toast('OTA flash complete — rebooting...');
        setTimeout(()=>location.reload(), 5500);
      }else{
        st.textContent='Error: '+(r.error||'OTA failed');
        toast('OTA failed: '+(r.error||'unknown error'));
      }
    }catch(err){
      st.textContent='Error: HTTP '+xhr.status;
      toast('OTA failed (HTTP '+xhr.status+')');
    }
  };
  xhr.onerror=()=>{st.textContent='Network error during upload';toast('Network error');};
  const fd=new FormData();
  fd.append('file',file,file.name);
  xhr.send(fd);
}

loadStats();
setInterval(loadStats, 3000);
</script>
</body>
</html>
)rawliteral";
