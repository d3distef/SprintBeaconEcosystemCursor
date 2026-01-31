#pragma once
#include <Arduino.h>

// Served at GET /log
static const char SBLOG_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>SBLog</title>
  <style>
    :root { color-scheme: dark; }
    body { font-family: system-ui, Arial; margin: 0; background:#0b0b0f; color:#e8ecf1; }
    header { position: sticky; top:0; background:#0b0b0f; border-bottom:1px solid #202733; padding:10px; z-index:10; }
    .row { display:flex; flex-wrap:wrap; gap:8px; align-items:center; }
    .pill { background:#191c23; padding:6px 10px; border-radius:999px; border:1px solid #232a36; font-size:12px; }
    button, input, select { font: inherit; }
    button {
      background:#2a2f3a; color:#fff; border:0; border-radius:10px; padding:8px 12px; cursor:pointer;
    }
    button:hover { background:#3a4150; }
    button.tog { background:#1d2230; border:1px solid #2b3344; }
    button.tog.on { background:#2d5a3a; border:1px solid #3c7a4e; }
    button.tog.off { background:#5a2d2d; border:1px solid #7a3c3c; }
    input[type="text"] {
      background:#0e1117; color:#e8ecf1; border:1px solid #202733; border-radius:10px; padding:8px 10px;
      min-width: 220px;
    }
    main { padding: 10px; }
    #logWrap { border:1px solid #202733; border-radius:12px; overflow:hidden; }
    #log {
      height: calc(100vh - 170px);
      overflow:auto;
      background:#0e1117;
      padding:10px;
      white-space: pre;
      font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, "Liberation Mono", "Courier New", monospace;
      font-size: 12px;
      line-height: 1.35;
    }
    .muted { color:#9aa4b2; }
    .err { color:#ff8c8c; }
    .warn { color:#ffd28c; }
    .info { color:#9ad0ff; }
    .dbg { color:#b9a6ff; }
    .kv { display:flex; gap:8px; flex-wrap:wrap; }
    a { color:#86c5ff; }
  </style>
</head>
<body>
<header>
  <div class="row">
    <span class="pill">Device: <b id="dev">...</b></span>
    <span class="pill">WS: <b id="wsState" class="muted">disconnected</b></span>
    <span class="pill">Clients: <b id="clients">?</b></span>
    <span class="pill">Msgs/s: <b id="mps">?</b></span>
    <span class="pill">Dropped: <b id="dropped">?</b></span>
    <span class="pill">Heap: <b id="heap">?</b></span>
    <span class="pill">Uptime: <b id="uptime">?</b></span>
  </div>

  <div class="row" style="margin-top:10px;">
    <button id="btnPause" class="tog on" title="Pause auto-scroll (still appends)">Pause Scroll: ON</button>
    <button id="btnFreeze" class="tog off" title="Freeze rendering (still receives & buffers)">Freeze: OFF</button>
    <button id="btnClear">Clear View</button>

    <button id="btnDownloadVisible">Download Visible</button>
    <button id="btnDownloadAll">Download Full Buffer</button>

    <input id="filter" type="text" placeholder="Filter text (client-side)"/>
    <input id="search" type="text" placeholder="Search (Ctrl+F also works)"/>
    <button id="btnFindNext">Find Next</button>

    <span class="pill">
      Levels:
      <label><input type="checkbox" id="lvD" checked> D</label>
      <label><input type="checkbox" id="lvI" checked> I</label>
      <label><input type="checkbox" id="lvW" checked> W</label>
      <label><input type="checkbox" id="lvE" checked> E</label>
    </span>
  </div>

  <div class="row" style="margin-top:10px;">
    <span class="pill">Tip: turn on <b>Freeze</b> if your browser gets laggy.</span>
    <span class="pill">Tip: <b>Pause Scroll</b> lets you read while logs keep coming.</span>
  </div>
</header>

<main>
  <div id="logWrap">
    <div id="log"></div>
  </div>
</main>

<script>
(() => {
  const logEl = document.getElementById('log');
  const wsStateEl = document.getElementById('wsState');
  const devEl = document.getElementById('dev');

  const btnPause = document.getElementById('btnPause');
  const btnFreeze = document.getElementById('btnFreeze');
  const btnClear = document.getElementById('btnClear');
  const btnDownloadVisible = document.getElementById('btnDownloadVisible');
  const btnDownloadAll = document.getElementById('btnDownloadAll');
  const filterEl = document.getElementById('filter');
  const searchEl = document.getElementById('search');
  const btnFindNext = document.getElementById('btnFindNext');

  const lvD = document.getElementById('lvD');
  const lvI = document.getElementById('lvI');
  const lvW = document.getElementById('lvW');
  const lvE = document.getElementById('lvE');

  const clientsEl = document.getElementById('clients');
  const mpsEl = document.getElementById('mps');
  const droppedEl = document.getElementById('dropped');
  const heapEl = document.getElementById('heap');
  const uptimeEl = document.getElementById('uptime');

  let pauseScroll = false;
  let freeze = false;

  function setTog(btn, on, labelOn, labelOff) {
    btn.classList.remove('on','off');
    btn.classList.add(on ? 'on' : 'off');
    btn.textContent = on ? labelOn : labelOff;
  }

  setTog(btnPause, true, 'Pause Scroll: ON', 'Pause Scroll: OFF');
  setTog(btnFreeze, false, 'Freeze: ON', 'Freeze: OFF');

  btnPause.onclick = () => {
    pauseScroll = !pauseScroll;
    setTog(btnPause, !pauseScroll, 'Pause Scroll: ON', 'Pause Scroll: OFF');
    // Note: ON means autoscroll enabled; we invert pauseScroll
  };

  btnFreeze.onclick = () => {
    freeze = !freeze;
    setTog(btnFreeze, freeze, 'Freeze: ON', 'Freeze: OFF');
  };

  btnClear.onclick = () => { logEl.textContent = ''; };

  function downloadText(filename, text) {
    const blob = new Blob([text], {type:'text/plain'});
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url; a.download = filename;
    document.body.appendChild(a);
    a.click();
    a.remove();
    URL.revokeObjectURL(url);
  }

  btnDownloadVisible.onclick = () => {
    downloadText('sblog_visible.txt', logEl.textContent);
  };

  btnDownloadAll.onclick = async () => {
    const r = await fetch('/log/buf');
    const t = await r.text();
    downloadText('sblog_buffer.txt', t);
  };

  // Search / Find Next
  let lastFindIdx = 0;
  function findNext() {
    const needle = searchEl.value;
    if (!needle) return;
    const hay = logEl.textContent;
    const idx = hay.indexOf(needle, lastFindIdx);
    const found = (idx >= 0) ? idx : hay.indexOf(needle, 0);
    if (found < 0) return;

    lastFindIdx = found + needle.length;

    // Scroll to approximate location by counting newlines up to found
    const before = hay.slice(0, found);
    const line = before.split('\n').length - 1;
    const lines = hay.split('\n');
    const approxTopLine = Math.max(0, line - 5);

    // Render-only element doesn’t support range highlighting easily.
    // We'll scroll by estimating line height.
    const lineHeight = 16; // approximate; good enough
    logEl.scrollTop = approxTopLine * lineHeight;
  }
  btnFindNext.onclick = findNext;

  // Filtering + levels (client-side)
  function passesFilters(line) {
    const f = filterEl.value.trim();
    if (f && !line.includes(f)) return false;

    // line format contains ][X] where X is D/I/W/E
    const m = line.match(/\]\[(D|I|W|E)\]\[/);
    if (m) {
      const lvl = m[1];
      if (lvl === 'D' && !lvD.checked) return false;
      if (lvl === 'I' && !lvI.checked) return false;
      if (lvl === 'W' && !lvW.checked) return false;
      if (lvl === 'E' && !lvE.checked) return false;
    }
    return true;
  }

  // Efficient append: keep a queue, render in batches
  let renderQueue = [];
  let renderTimer = null;

  function scheduleRender() {
    if (renderTimer) return;
    renderTimer = setTimeout(() => {
      renderTimer = null;
      if (freeze) {
        renderQueue.length = 0;
        return;
      }
      if (renderQueue.length === 0) return;

      // Build chunk with filtering
      let out = '';
      for (const line of renderQueue) {
        if (passesFilters(line)) out += line + '\n';
      }
      renderQueue.length = 0;

      if (out) {
        const atBottom = (logEl.scrollTop + logEl.clientHeight) >= (logEl.scrollHeight - 8);
        logEl.textContent += out;

        // Limit DOM size to keep browser fast (keep last ~200k chars)
        const maxChars = 200000;
        if (logEl.textContent.length > maxChars) {
          logEl.textContent = logEl.textContent.slice(logEl.textContent.length - maxChars);
        }

        if (!pauseScroll && atBottom) {
          logEl.scrollTop = logEl.scrollHeight;
        }
      }
    }, 50);
  }

  function onLogChunk(text) {
    // text may contain multiple lines
    const lines = text.split('\n');
    for (const line of lines) {
      if (!line) continue;
      renderQueue.push(line);
    }
    scheduleRender();
  }

  // Stats (from WS control frames)
  function updateStats(obj) {
    if (!obj) return;
    if (obj.clients !== undefined) clientsEl.textContent = obj.clients;
    if (obj.mps !== undefined) mpsEl.textContent = obj.mps;
    if (obj.dropped !== undefined) droppedEl.textContent = obj.dropped;
    if (obj.heap !== undefined) heapEl.textContent = obj.heap;
    if (obj.uptime !== undefined) uptimeEl.textContent = obj.uptime;
    if (obj.device !== undefined) devEl.textContent = obj.device;
  }

  // Connect WS on port 81 (separate from your main Web UI on 80)
  let ws;
  function connect() {
    const host = location.hostname || '192.168.4.1';
    const url = `ws://${host}:81/`;
    ws = new WebSocket(url);

    ws.onopen = () => {
      wsStateEl.textContent = 'connected';
      wsStateEl.className = '';
    };

    ws.onclose = () => {
      wsStateEl.textContent = 'disconnected (retrying...)';
      wsStateEl.className = 'muted';
      setTimeout(connect, 800);
    };

    ws.onerror = () => {
      wsStateEl.textContent = 'error';
      wsStateEl.className = 'err';
    };

    ws.onmessage = (ev) => {
      // We send two kinds: JSON stats frames prefixed with "__SBSTAT__"
      // and raw log chunks.
      if (typeof ev.data === 'string' && ev.data.startsWith('__SBSTAT__')) {
        try {
          const obj = JSON.parse(ev.data.slice('__SBSTAT__'.length));
          updateStats(obj);
        } catch {}
        return;
      }
      onLogChunk(String(ev.data));
    };
  }

  // Load buffer first (so you get context), then connect WS for live.
  async function init() {
    try {
      const r = await fetch('/log/buf');
      const t = await r.text();
      onLogChunk(t);
      // Start at bottom
      logEl.scrollTop = logEl.scrollHeight;
    } catch {}
    connect();
  }

  // Re-render view when filters change (simple approach: clear + refetch buffer)
  async function refreshFromBuffer() {
    try {
      const r = await fetch('/log/buf');
      const t = await r.text();
      logEl.textContent = '';
      onLogChunk(t);
      logEl.scrollTop = logEl.scrollHeight;
    } catch {}
  }

  filterEl.oninput = () => refreshFromBuffer();
  lvD.onchange = lvI.onchange = lvW.onchange = lvE.onchange = () => refreshFromBuffer();

  init();
})();
</script>
</body>
</html>
)HTML";
