#pragma once

static const char WEB_UI_HTML[] = R"rawliteral(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no, viewport-fit=cover">
<meta name="theme-color" content="#0b0d12">
<title>FNS Album</title>
<style>
  :root {
    --bg: #0b0d12;
    --surface: #151922;
    --surface-2: #1f2533;
    --border: rgba(255,255,255,0.08);
    --text: #f3f5f8;
    --muted: #8b95a7;
    --accent: #0ab9e6;
    --red: #e60012;
    --success: #22c55e;
    --radius: 10px;
  }
  * { box-sizing: border-box; -webkit-tap-highlight-color: transparent; }
  html, body {
    margin: 0; padding: 0;
    background: var(--bg); color: var(--text);
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
    overscroll-behavior-y: contain;
  }

  header {
    position: sticky; top: 0; z-index: 30;
    background: rgba(11, 13, 18, 0.88);
    backdrop-filter: blur(14px);
    -webkit-backdrop-filter: blur(14px);
    border-bottom: 1px solid var(--border);
    padding: 12px 14px 10px;
  }
  .top-row {
    display: flex; align-items: center; justify-content: space-between; gap: 10px;
    margin-bottom: 10px;
  }
  .brand { display: flex; align-items: center; gap: 8px; }
  .dot {
    width: 10px; height: 10px; border-radius: 50%;
    background: var(--red); box-shadow: 0 0 10px var(--red);
  }
  .brand h1 { margin: 0; font-size: 18px; font-weight: 700; letter-spacing: -0.2px; }
  .subtitle { font-size: 12px; color: var(--muted); }

  .btn {
    border: 1px solid var(--border); background: var(--surface-2); color: var(--text);
    padding: 7px 12px; border-radius: 999px; font-size: 13px; font-weight: 600;
    cursor: pointer; display: inline-flex; align-items: center; gap: 6px;
    transition: transform .1s, background .15s;
    text-decoration: none;
  }
  .btn:active { transform: scale(0.96); }
  .btn-primary { background: var(--accent); color: #05131a; border-color: transparent; }
  .btn-danger { background: var(--red); color: #fff; border-color: transparent; }
  .btn:disabled { opacity: 0.45; pointer-events: none; }

  .tabs {
    display: flex; gap: 8px; overflow-x: auto; scrollbar-width: none;
  }
  .tabs::-webkit-scrollbar { display: none; }
  .tab {
    flex: 1; text-align: center; padding: 8px 10px; border-radius: 10px;
    background: var(--surface); color: var(--muted); font-size: 13px; font-weight: 600;
    border: 1px solid var(--border); cursor: pointer; white-space: nowrap;
  }
  .tab.active {
    background: var(--text); color: var(--bg); border-color: var(--text);
  }
  .tab span { opacity: 0.7; font-weight: 500; font-size: 12px; margin-left: 4px; }

  main { padding: 4px 4px 96px; max-width: 1200px; margin: 0 auto; }
  .grid {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 3px;
  }
  @media (min-width: 640px)  { .grid { grid-template-columns: repeat(4, 1fr); gap: 6px; } }
  @media (min-width: 960px)  { .grid { grid-template-columns: repeat(5, 1fr); gap: 8px; } }
  @media (min-width: 1200px) { .grid { grid-template-columns: repeat(6, 1fr); gap: 8px; } }

  .card {
    position: relative; aspect-ratio: 1 / 1; background: var(--surface);
    overflow: hidden; cursor: pointer; user-select: none; border-radius: 4px;
  }
  .card img, .card video {
    width: 100%; height: 100%; object-fit: cover; display: block;
    background: #11151d; transition: transform .2s ease, opacity .2s ease;
  }
  .card.selected img, .card.selected video {
    transform: scale(0.88); border-radius: 8px; opacity: 0.78;
  }
  .card.selected { outline: 2px solid var(--accent); outline-offset: -2px; background: #0c2230; }

  .video-badge {
    position: absolute; bottom: 6px; right: 6px;
    background: rgba(0, 0, 0, 0.72); color: #fff;
    padding: 3px 7px; border-radius: 6px; font-size: 11px; font-weight: 700;
    display: flex; align-items: center; gap: 4px; backdrop-filter: blur(4px);
    pointer-events: none;
  }
  .select-check {
    position: absolute; top: 6px; left: 6px; width: 24px; height: 24px;
    border-radius: 50%; border: 2px solid rgba(255,255,255,0.85);
    background: rgba(0,0,0,0.45); display: none; align-items: center; justify-content: center;
    color: #05131a; font-weight: 900; font-size: 14px; pointer-events: none;
  }
  body.select-mode .select-check { display: flex; }
  .card.selected .select-check { background: var(--accent); border-color: var(--accent); }

  .loader-wrap { text-align: center; padding: 24px 12px; color: var(--muted); font-size: 14px; }
  .empty-state { text-align: center; padding: 64px 20px; color: var(--muted); }

  .batch-bar {
    position: fixed; left: 0; right: 0; bottom: 0; z-index: 40;
    background: rgba(21, 25, 34, 0.96); backdrop-filter: blur(14px);
    border-top: 1px solid var(--border);
    padding: 10px 14px calc(10px + env(safe-area-inset-bottom));
    display: none; flex-direction: column; gap: 8px;
  }
  body.select-mode .batch-bar { display: flex; }
  .batch-row {
    display: flex; align-items: center; justify-content: space-between; gap: 8px; flex-wrap: wrap;
  }
  .batch-count { font-size: 14px; font-weight: 700; }
  .batch-actions { display: flex; gap: 8px; flex-wrap: wrap; }
  .progress-wrap {
    width: 100%; height: 6px; background: var(--surface-2); border-radius: 99px;
    overflow: hidden; display: none;
  }
  .progress-bar {
    height: 100%; width: 0%; background: var(--accent); transition: width .15s linear;
  }

  .lightbox {
    position: fixed; inset: 0; z-index: 60; background: #000;
    display: none; flex-direction: column;
  }
  .lightbox.open { display: flex; }
  .lb-top {
    display: flex; align-items: center; justify-content: space-between;
    padding: 12px 14px; background: linear-gradient(to bottom, rgba(0,0,0,0.8), transparent);
    position: absolute; top: 0; left: 0; right: 0; z-index: 2;
  }
  .lb-meta { display: flex; flex-direction: column; min-width: 0; }
  .lb-date { font-size: 14px; font-weight: 700; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .lb-sub { font-size: 12px; color: #b8c0cf; }

  .lb-stage {
    flex: 1; display: flex; align-items: center; justify-content: center;
    position: relative; overflow: hidden; padding: 56px 0 74px;
  }
  .lb-stage img, .lb-stage video {
    max-width: 100%; max-height: 100%; object-fit: contain; outline: none;
  }
  .lb-nav {
    position: absolute; top: 50%; transform: translateY(-50%);
    width: 44px; height: 44px; border-radius: 50%;
    border: none; background: rgba(20, 24, 34, 0.65); color: #fff;
    font-size: 22px; cursor: pointer; display: flex; align-items: center; justify-content: center;
    backdrop-filter: blur(6px);
  }
  .lb-prev { left: 10px; }
  .lb-next { right: 10px; }

  .lb-bottom {
    position: absolute; bottom: 0; left: 0; right: 0; z-index: 2;
    padding: 12px 16px calc(12px + env(safe-area-inset-bottom));
    background: linear-gradient(to top, rgba(0,0,0,0.88), transparent);
    display: flex; justify-content: center; gap: 12px;
  }

  .toast {
    position: fixed; bottom: 84px; left: 50%; transform: translateX(-50%);
    background: #1f2937; color: #fff; padding: 10px 16px; border-radius: 999px;
    font-size: 13px; font-weight: 600; z-index: 100; opacity: 0; pointer-events: none;
    transition: opacity .2s ease; box-shadow: 0 8px 24px rgba(0,0,0,0.45);
    max-width: 90vw; text-align: center;
  }
  .toast.show { opacity: 1; }
</style>
</head>
<body>

<header>
  <div class="top-row">
    <div class="brand">
      <div class="dot"></div>
      <div>
        <h1>FNS Album <span style="font-size:11px;font-weight:500;color:var(--muted);">v1.0.0 • feliphexp (FNS)</span></h1>
        <div class="subtitle" id="statusText">Carregando álbum...</div>
      </div>
    </div>
    <button class="btn" id="toggleSelectBtn">Selecionar</button>
  </div>
  <div class="tabs">
    <button class="tab active" data-filter="all">Todos <span id="cntAll">0</span></button>
    <button class="tab" data-filter="photos">Fotos <span id="cntPhotos">0</span></button>
    <button class="tab" data-filter="videos">Vídeos <span id="cntVideos">0</span></button>
  </div>
</header>

<main>
  <div class="grid" id="grid"></div>
  <div class="empty-state" id="emptyState" style="display:none;">
    Nenhuma mídia encontrada nesta categoria.
  </div>
  <div class="loader-wrap" id="loaderWrap">
    <button class="btn" id="loadMoreBtn" style="display:none;">Carregar mais</button>
    <div id="loadingMsg">Carregando...</div>
  </div>
</main>

<div class="batch-bar" id="batchBar">
  <div class="progress-wrap" id="zipProgressWrap">
    <div class="progress-bar" id="zipProgressBar"></div>
  </div>
  <div class="batch-row">
    <div class="batch-count" id="batchCount">0 selecionados</div>
    <div class="batch-actions">
      <button class="btn" id="selectAllBtn">Marcar visíveis</button>
      <button class="btn" id="clearSelBtn">Limpar</button>
      <button class="btn" id="batchSeqBtn" disabled>Baixar 1 a 1</button>
      <button class="btn btn-primary" id="batchZipBtn" disabled>Baixar .ZIP</button>
    </div>
  </div>
</div>

<div class="lightbox" id="lightbox">
  <div class="lb-top">
    <div class="lb-meta">
      <div class="lb-date" id="lbDate"></div>
      <div class="lb-sub" id="lbSub"></div>
    </div>
    <button class="btn" id="lbCloseBtn">✕ Fechar</button>
  </div>
  <div class="lb-stage" id="lbStage">
    <button class="lb-nav lb-prev" id="lbPrevBtn" aria-label="Anterior">‹</button>
    <div id="lbMediaContainer" style="width:100%;height:100%;display:flex;align-items:center;justify-content:center;"></div>
    <button class="lb-nav lb-next" id="lbNextBtn" aria-label="Próximo">›</button>
  </div>
  <div class="lb-bottom">
    <a class="btn btn-primary" id="lbDownloadBtn" download>⬇ Baixar</a>
    <button class="btn" id="lbShareBtn">↗ Compartilhar</button>
  </div>
</div>

<div class="toast" id="toast"></div>

<script>
(() => {
  const PAGE_LIMIT = 48;
  let currentFilter = 'all';
  let currentPage = 1;
  let hasMore = true;
  let isLoading = false;
  let items = [];
  let selectMode = false;
  const selectedPaths = new Set();
  let lbIndex = -1;

  const grid = document.getElementById('grid');
  const emptyState = document.getElementById('emptyState');
  const loadMoreBtn = document.getElementById('loadMoreBtn');
  const loadingMsg = document.getElementById('loadingMsg');
  const statusText = document.getElementById('statusText');
  const toggleSelectBtn = document.getElementById('toggleSelectBtn');
  const batchCount = document.getElementById('batchCount');
  const batchZipBtn = document.getElementById('batchZipBtn');
  const batchSeqBtn = document.getElementById('batchSeqBtn');
  const zipProgressWrap = document.getElementById('zipProgressWrap');
  const zipProgressBar = document.getElementById('zipProgressBar');

  const lightbox = document.getElementById('lightbox');
  const lbMediaContainer = document.getElementById('lbMediaContainer');
  const lbDate = document.getElementById('lbDate');
  const lbSub = document.getElementById('lbSub');
  const lbDownloadBtn = document.getElementById('lbDownloadBtn');
  const lbShareBtn = document.getElementById('lbShareBtn');
  const toastEl = document.getElementById('toast');

  let toastTimer = null;
  function showToast(msg, ms = 2600) {
    toastEl.textContent = msg;
    toastEl.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toastEl.classList.remove('show'), ms);
  }

  function formatSize(bytes) {
    if (bytes < 1024) return bytes + ' B';
    if (bytes < 1048576) return (bytes / 1024).toFixed(1) + ' KB';
    return (bytes / 1048576).toFixed(1) + ' MB';
  }

  function encodePath(p) {
    return p.split('/').map(encodeURIComponent).join('/');
  }

  const videoObserver = new IntersectionObserver((entries) => {
    for (const entry of entries) {
      if (entry.isIntersecting) {
        const v = entry.target;
        if (!v.src && v.dataset.src) {
          v.src = v.dataset.src;
        }
        videoObserver.unobserve(v);
      }
    }
  }, { rootMargin: '250px' });

  const scrollObserver = new IntersectionObserver((entries) => {
    if (entries[0].isIntersecting && hasMore && !isLoading) {
      loadPage(false);
    }
  }, { rootMargin: '400px' });
  scrollObserver.observe(document.getElementById('loaderWrap'));

  async function loadPage(reset = false) {
    if (isLoading) return;
    isLoading = true;

    if (reset) {
      currentPage = 1;
      hasMore = true;
      items = [];
      grid.innerHTML = '';
      emptyState.style.display = 'none';
    }

    loadingMsg.style.display = 'block';
    loadingMsg.textContent = 'Carregando...';
    loadMoreBtn.style.display = 'none';

    try {
      const url = `/api/media?page=${currentPage}&limit=${PAGE_LIMIT}&filter=${currentFilter}`;
      const res = await fetch(url);
      if (!res.ok) throw new Error('HTTP ' + res.status);
      const data = await res.json();

      document.getElementById('cntAll').textContent = data.total_all;
      document.getElementById('cntPhotos').textContent = data.total_photos;
      document.getElementById('cntVideos').textContent = data.total_videos;
      statusText.textContent = `${data.total_all} mídias no console`;

      hasMore = !!data.has_more;
      const startIndex = items.length;
      for (const it of data.items) {
        items.push(it);
      }
      renderItems(data.items, startIndex);

      if (items.length === 0) {
        emptyState.style.display = 'block';
        loadingMsg.style.display = 'none';
      } else if (hasMore) {
        currentPage++;
        loadingMsg.style.display = 'none';
        loadMoreBtn.style.display = 'inline-flex';
      } else {
        loadingMsg.textContent = `Fim do álbum (${items.length} itens)`;
      }
    } catch (err) {
      loadingMsg.textContent = 'Erro ao conectar ao Switch.';
      loadMoreBtn.style.display = 'inline-flex';
      showToast('Falha ao carregar lista: ' + err.message);
    } finally {
      isLoading = false;
    }
  }

  function renderItems(batch, startIndex) {
    const frag = document.createDocumentFragment();
    batch.forEach((item, offset) => {
      const idx = startIndex + offset;
      const card = document.createElement('div');
      card.className = 'card' + (selectedPaths.has(item.path) ? ' selected' : '');
      card.dataset.index = idx;
      card.dataset.path = item.path;

      const mediaUrl = '/media/' + encodePath(item.path);
      if (item.is_video) {
        const vid = document.createElement('video');
        vid.dataset.src = mediaUrl + '#t=0.1';
        vid.muted = true;
        vid.playsInline = true;
        vid.preload = 'metadata';
        card.appendChild(vid);
        videoObserver.observe(vid);

        const badge = document.createElement('div');
        badge.className = 'video-badge';
        badge.innerHTML = '▶ ' + formatSize(item.size);
        card.appendChild(badge);
      } else {
        const img = document.createElement('img');
        img.src = mediaUrl;
        img.loading = 'lazy';
        img.decoding = 'async';
        img.alt = item.name;
        card.appendChild(img);
      }

      const check = document.createElement('div');
      check.className = 'select-check';
      check.textContent = '✓';
      card.appendChild(check);

      let pressTimer = null;
      card.addEventListener('touchstart', () => {
        if (!selectMode) {
          pressTimer = setTimeout(() => {
            setSelectMode(true);
            toggleSelection(item.path, card);
          }, 450);
        }
      }, { passive: true });
      card.addEventListener('touchend', () => clearTimeout(pressTimer));
      card.addEventListener('touchmove', () => clearTimeout(pressTimer));

      card.addEventListener('click', () => {
        if (selectMode) {
          toggleSelection(item.path, card);
        } else {
          openLightbox(idx);
        }
      });

      frag.appendChild(card);
    });
    grid.appendChild(frag);
  }

  document.querySelectorAll('.tab').forEach(btn => {
    btn.addEventListener('click', () => {
      const f = btn.dataset.filter;
      if (f === currentFilter) return;
      document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
      btn.classList.add('active');
      currentFilter = f;
      loadPage(true);
    });
  });

  loadMoreBtn.addEventListener('click', () => loadPage(false));

  function setSelectMode(on) {
    selectMode = on;
    document.body.classList.toggle('select-mode', on);
    toggleSelectBtn.textContent = on ? 'Cancelar' : 'Selecionar';
    if (!on) {
      selectedPaths.clear();
      document.querySelectorAll('.card.selected').forEach(c => c.classList.remove('selected'));
    }
    updateBatchUI();
  }

  function toggleSelection(path, cardEl) {
    if (selectedPaths.has(path)) {
      selectedPaths.delete(path);
      cardEl.classList.remove('selected');
    } else {
      selectedPaths.add(path);
      cardEl.classList.add('selected');
    }
    updateBatchUI();
  }

  function updateBatchUI() {
    const n = selectedPaths.size;
    batchCount.textContent = n === 1 ? '1 selecionado' : `${n} selecionados`;
    batchZipBtn.disabled = n === 0;
    batchSeqBtn.disabled = n === 0;
  }

  toggleSelectBtn.addEventListener('click', () => setSelectMode(!selectMode));

  document.getElementById('selectAllBtn').addEventListener('click', () => {
    document.querySelectorAll('.card').forEach(c => {
      selectedPaths.add(c.dataset.path);
      c.classList.add('selected');
    });
    updateBatchUI();
  });

  document.getElementById('clearSelBtn').addEventListener('click', () => {
    selectedPaths.clear();
    document.querySelectorAll('.card.selected').forEach(c => c.classList.remove('selected'));
    updateBatchUI();
  });

  batchSeqBtn.addEventListener('click', async () => {
    const list = Array.from(selectedPaths);
    if (!list.length) return;
    showToast(`Iniciando ${list.length} downloads...`);
    for (let i = 0; i < list.length; i++) {
      const a = document.createElement('a');
      a.href = '/download/' + encodePath(list[i]);
      a.download = list[i].split('/').pop();
      document.body.appendChild(a);
      a.click();
      a.remove();
      await new Promise(r => setTimeout(r, 450));
    }
  });

  const CRC_TABLE = (() => {
    const t = new Uint32Array(256);
    for (let i = 0; i < 256; i++) {
      let c = i;
      for (let k = 0; k < 8; k++) c = (c & 1) ? (0xEDB88320 ^ (c >>> 1)) : (c >>> 1);
      t[i] = c >>> 0;
    }
    return t;
  })();

  function crc32(bytes) {
    let crc = 0xFFFFFFFF;
    for (let i = 0; i < bytes.length; i++) {
      crc = CRC_TABLE[(crc ^ bytes[i]) & 0xFF] ^ (crc >>> 8);
    }
    return (crc ^ 0xFFFFFFFF) >>> 0;
  }

  function buildZipBlob(files) {
    const enc = new TextEncoder();
    const parts = [];
    const central = [];
    let offset = 0;

    for (const f of files) {
      const nameBytes = enc.encode(f.name);
      const data = f.data;
      const crc = crc32(data);
      const size = data.length;

      const lh = new ArrayBuffer(30 + nameBytes.length);
      const lv = new DataView(lh);
      lv.setUint32(0, 0x04034b50, true);
      lv.setUint16(4, 20, true);
      lv.setUint16(6, 0x0800, true);
      lv.setUint16(8, 0, true);
      lv.setUint16(10, 0, true);
      lv.setUint16(12, 0x5421, true);
      lv.setUint32(14, crc, true);
      lv.setUint32(18, size, true);
      lv.setUint32(22, size, true);
      lv.setUint16(26, nameBytes.length, true);
      lv.setUint16(28, 0, true);
      new Uint8Array(lh, 30).set(nameBytes);

      parts.push(new Uint8Array(lh), data);

      const ch = new ArrayBuffer(46 + nameBytes.length);
      const cv = new DataView(ch);
      cv.setUint32(0, 0x02014b50, true);
      cv.setUint16(4, 20, true);
      cv.setUint16(6, 20, true);
      cv.setUint16(8, 0x0800, true);
      cv.setUint16(10, 0, true);
      cv.setUint16(12, 0, true);
      cv.setUint16(14, 0x5421, true);
      cv.setUint32(16, crc, true);
      cv.setUint32(20, size, true);
      cv.setUint32(24, size, true);
      cv.setUint16(28, nameBytes.length, true);
      cv.setUint16(30, 0, true);
      cv.setUint16(32, 0, true);
      cv.setUint16(34, 0, true);
      cv.setUint16(36, 0, true);
      cv.setUint32(38, 0, true);
      cv.setUint32(42, offset, true);
      new Uint8Array(ch, 46).set(nameBytes);
      central.push(new Uint8Array(ch));

      offset += lh.byteLength + size;
    }

    let cdSize = 0;
    for (const c of central) { parts.push(c); cdSize += c.byteLength; }

    const eocd = new ArrayBuffer(22);
    const ev = new DataView(eocd);
    ev.setUint32(0, 0x06054b50, true);
    ev.setUint16(4, 0, true);
    ev.setUint16(6, 0, true);
    ev.setUint16(8, files.length, true);
    ev.setUint16(10, files.length, true);
    ev.setUint32(12, cdSize, true);
    ev.setUint32(16, offset, true);
    ev.setUint16(20, 0, true);
    parts.push(new Uint8Array(eocd));

    return new Blob(parts, { type: 'application/zip' });
  }

  batchZipBtn.addEventListener('click', async () => {
    const list = Array.from(selectedPaths);
    if (!list.length) return;

    batchZipBtn.disabled = true;
    batchSeqBtn.disabled = true;
    zipProgressWrap.style.display = 'block';
    zipProgressBar.style.width = '0%';

    try {
      const files = [];
      for (let i = 0; i < list.length; i++) {
        const p = list[i];
        batchCount.textContent = `Baixando ${i + 1}/${list.length}...`;
        const res = await fetch('/media/' + encodePath(p));
        if (!res.ok) throw new Error('Falha ao baixar ' + p);
        const buf = new Uint8Array(await res.arrayBuffer());
        files.push({ name: p.split('/').pop(), data: buf });
        zipProgressBar.style.width = Math.round(((i + 1) / list.length) * 100) + '%';
      }

      batchCount.textContent = 'Gerando arquivo .ZIP...';
      const zipBlob = buildZipBlob(files);
      const url = URL.createObjectURL(zipBlob);
      const a = document.createElement('a');
      const stamp = new Date().toISOString().slice(0, 10).replace(/-/g, '');
      a.href = url;
      a.download = `FNS_Album_${stamp}_${files.length}itens.zip`;
      document.body.appendChild(a);
      a.click();
      a.remove();
      setTimeout(() => URL.revokeObjectURL(url), 15000);
      showToast('ZIP pronto! Download iniciado.');
    } catch (err) {
      showToast('Erro no lote: ' + err.message, 3500);
    } finally {
      zipProgressWrap.style.display = 'none';
      updateBatchUI();
    }
  });

  function openLightbox(index) {
    if (index < 0 || index >= items.length) return;
    lbIndex = index;
    const item = items[index];
    const mediaUrl = '/media/' + encodePath(item.path);
    const dlUrl = '/download/' + encodePath(item.path);

    lbDate.textContent = item.date;
    lbSub.textContent = `${item.name} • ${formatSize(item.size)}`;
    lbDownloadBtn.href = dlUrl;
    lbDownloadBtn.download = item.name;

    lbMediaContainer.innerHTML = '';
    if (item.is_video) {
      const v = document.createElement('video');
      v.src = mediaUrl;
      v.controls = true;
      v.playsInline = true;
      v.autoplay = true;
      lbMediaContainer.appendChild(v);
    } else {
      const img = document.createElement('img');
      img.src = mediaUrl;
      img.alt = item.name;
      lbMediaContainer.appendChild(img);
    }

    lightbox.classList.add('open');
    document.body.style.overflow = 'hidden';
  }

  function closeLightbox() {
    lightbox.classList.remove('open');
    lbMediaContainer.innerHTML = '';
    document.body.style.overflow = '';
    lbIndex = -1;
  }

  document.getElementById('lbCloseBtn').addEventListener('click', closeLightbox);
  document.getElementById('lbPrevBtn').addEventListener('click', () => {
    if (lbIndex > 0) openLightbox(lbIndex - 1);
  });
  document.getElementById('lbNextBtn').addEventListener('click', () => {
    if (lbIndex < items.length - 1) openLightbox(lbIndex + 1);
  });

  let touchStartX = 0;
  const lbStage = document.getElementById('lbStage');
  lbStage.addEventListener('touchstart', e => {
    touchStartX = e.changedTouches[0].screenX;
  }, { passive: true });
  lbStage.addEventListener('touchend', e => {
    const dx = e.changedTouches[0].screenX - touchStartX;
    if (Math.abs(dx) > 55) {
      if (dx > 0 && lbIndex > 0) openLightbox(lbIndex - 1);
      if (dx < 0 && lbIndex < items.length - 1) openLightbox(lbIndex + 1);
    }
  }, { passive: true });

  window.addEventListener('keydown', e => {
    if (!lightbox.classList.contains('open')) return;
    if (e.key === 'Escape') closeLightbox();
    if (e.key === 'ArrowLeft' && lbIndex > 0) openLightbox(lbIndex - 1);
    if (e.key === 'ArrowRight' && lbIndex < items.length - 1) openLightbox(lbIndex + 1);
  });

  lbShareBtn.addEventListener('click', async () => {
    if (lbIndex < 0) return;
    const item = items[lbIndex];
    const mediaUrl = '/media/' + encodePath(item.path);

    if (!navigator.share) {
      showToast('Compartilhamento nativo não suportado neste navegador. Use Baixar.');
      return;
    }

    try {
      showToast('Preparando arquivo para compartilhar...');
      const res = await fetch(mediaUrl);
      const blob = await res.blob();
      const mime = item.is_video ? 'video/mp4' : 'image/jpeg';
      const file = new File([blob], item.name, { type: mime });

      if (navigator.canShare && navigator.canShare({ files: [file] })) {
        await navigator.share({ files: [file], title: item.name });
      } else {
        await navigator.share({ title: item.name, url: window.location.origin + mediaUrl });
      }
    } catch (err) {
      if (err.name !== 'AbortError') {
        showToast('Não foi possível compartilhar: ' + err.message);
      }
    }
  });

  loadPage(true);
})();
</script>
</body>
</html>
)rawliteral";
