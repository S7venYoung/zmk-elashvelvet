/* SPDX-License-Identifier: MIT */
'use strict';
(() => {
  const $ = id => document.getElementById(id);
  const W = 128, H = 64, STORE = 'offsetkey.studio.v1';
  const SERVICE = 'ae760000-6699-4a8c-857a-8d186f950d64';
  const CHAR = 'ae760001-6699-4a8c-857a-8d186f950d64';
  const FIELD_META = [
    {key: 'battery', label: '分体电量', def: {show: true, x: 2, y: 2}},
    {key: 'output', label: '输出通道', def: {show: true, x: 2, y: 14}},
    {key: 'layer', label: '当前层级', def: {show: true, x: 2, y: 26}},
    {key: 'wpm', label: '实时 WPM', def: {show: true, x: 2, y: 52}},
  ];
  const ERRORS = [
    '', '设备拒绝请求，请确认 Offsetkey 固件版本', '分块顺序错误，请重试',
    '图案或校验失败', '闪存写入失败', '无线应答超时', '通道错误', '保存主题设置失败',
    '设备忙，请稍候', '请先上传自定义 128×64 主题',
  ];

  const spriteIds = Object.keys(window.sprites || {});
  const defaultState = () => ({
    name: 'Offsetkey 邦戈猫',
    id: spriteIds[0] || 'cat',
    bits: null,
    dark: true,
    motion: 'auto',
    scale: 85,
    art: {x: 56, y: 4},
    battery: {show: true, x: 2, y: 2},
    output: {show: true, x: 2, y: 14},
    layer: {show: true, x: 2, y: 26},
    wpm: {show: true, x: 2, y: 52},
  });

  let doc = defaultState();
  let frame = 0, playing = true, zoom2x = true;
  let drag = null, busy = false, cancelled = false;

  const canvas = $('oled');
  const ctx = canvas.getContext('2d');

  function toast(msg) {
    const t = $('toast');
    t.textContent = msg;
    t.hidden = false;
    clearTimeout(toast._t);
    toast._t = setTimeout(() => { t.hidden = true; }, 2200);
  }

  function artSize() {
    const s = Math.max(35, Math.min(100, doc.scale || 85)) / 100;
    const h = Math.max(16, Math.min(H, Math.round(H * s)));
    const w = Math.max(16, Math.min(W, Math.round(h * 1.15)));
    return [w, h];
  }

  function fieldText(key) {
    if (key === 'battery') return `L${$('batL').value} R${$('batR').value}`;
    if (key === 'output') return $('conn').value;
    if (key === 'layer') return ($('layer').value || 'BASE').slice(0, 10);
    return `${$('wpm').value || 0}W`;
  }

  function frameCount() {
    if (doc.motion === 'off') return 1;
    const n = doc.bits?.length || window.sprites?.[doc.id]?.length || 1;
    return Math.max(1, Math.min(4, n));
  }

  function renderFrameToCanvas(targetCtx, frameIdx, withOverlays) {
    const fg = doc.dark ? '#ffffff' : '#000000';
    const bg = doc.dark ? '#000000' : '#ffffff';
    targetCtx.fillStyle = bg;
    targetCtx.fillRect(0, 0, W, H);
    targetCtx.imageSmoothingEnabled = false;

    const [aw, ah] = artSize();
    const dy = doc.motion === 'bounce' ? ((frameIdx % 2) ? 2 : 0) : 0;
    if (typeof window.drawArt === 'function') {
      const artImg = window.drawArt(doc, frameIdx, fg, bg);
      targetCtx.drawImage(artImg, doc.art.x, doc.art.y + dy, aw, ah);
    }

    if (withOverlays) {
      targetCtx.font = 'bold 8px monospace';
      targetCtx.textBaseline = 'top';
      for (const f of FIELD_META) {
        const cfg = doc[f.key];
        if (!cfg?.show) continue;
        const txt = fieldText(f.key);
        const tw = Math.ceil(targetCtx.measureText(txt).width) + 2;
        targetCtx.fillStyle = bg;
        targetCtx.fillRect(cfg.x, cfg.y, tw, 9);
        targetCtx.fillStyle = fg;
        targetCtx.fillText(txt, cfg.x + 1, cfg.y + 1);
      }
    }
  }

  function draw() {
    const n = frameCount();
    const idx = doc.motion === 'bounce' && n > 1
      ? [0, 1, 2, 3, 2, 1][frame % (n * 2 - 2 || 1)] % n
      : frame % n;
    renderFrameToCanvas(ctx, idx, true);
  }

  function packCustomTheme() {
    const n = frameCount();
    const [aw, ah] = artSize();
    const body = new Uint8Array(16 + n * 1024);
    body[0] = 2; // version 2: 128x64 Dongle OLED
    body[1] = 0; // single screen
    body[2] = (doc.dark ? 1 : 0) | (doc.motion === 'bounce' ? 2 : 0);
    body[3] = n;
    body[4] = Math.max(0, Math.min(127, Math.round(doc.art.x)));
    body[5] = Math.max(0, Math.min(63, Math.round(doc.art.y)));
    body[6] = aw;
    body[7] = ah;
    FIELD_META.forEach((f, i) => {
      const cfg = doc[f.key];
      if (cfg?.show) {
        body[8 + i * 2] = Math.max(0, Math.min(127, Math.round(cfg.x)));
        body[9 + i * 2] = Math.max(0, Math.min(63, Math.round(cfg.y)));
      } else {
        body[8 + i * 2] = 255;
        body[9 + i * 2] = 0;
      }
    });

    const off = document.createElement('canvas');
    off.width = W; off.height = H;
    const octx = off.getContext('2d');
    for (let f = 0; f < n; f++) {
      // Render artwork on light bg (black=ink) so bit 1 always means "ink pixel".
      const savedDark = doc.dark;
      doc.dark = false;
      renderFrameToCanvas(octx, f, false);
      doc.dark = savedDark;
      const px = octx.getImageData(0, 0, W, H).data;
      const base = 16 + f * 1024;
      for (let y = 0; y < H; y++) {
        for (let x = 0; x < W; x++) {
          const v = px[(y * W + x) * 4];
          if (v < 128) body[base + y * 16 + (x >> 3)] |= 0x80 >> (x & 7);
        }
      }
    }
    let crc = -1;
    for (const b of body) {
      crc ^= b;
      for (let i = 0; i < 8; i++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
    }
    return {body, crc: (~crc) >>> 0};
  }

  function buildTiles() {
    const host = $('tiles');
    host.replaceChildren();
    for (const id of spriteIds.slice(0, 16)) {
      const btn = document.createElement('button');
      btn.title = id;
      const c = document.createElement('canvas');
      c.width = 40; c.height = 28;
      const g = c.getContext('2d');
      g.fillStyle = '#fff'; g.fillRect(0, 0, 40, 28);
      if (typeof window.drawArt === 'function') {
        g.drawImage(window.drawArt({id}, 0, '#000', '#fff'), 4, 2, 32, 24);
      }
      btn.append(c);
      btn.classList.toggle('active', !doc.bits && doc.id === id);
      btn.onclick = () => {
        doc.id = id; doc.bits = null;
        buildTiles(); draw();
      };
      host.append(btn);
    }
  }

  function buildFields() {
    const host = $('fields');
    host.replaceChildren();
    for (const f of FIELD_META) {
      const row = document.createElement('div');
      row.className = 'field-row';
      const label = document.createElement('label');
      const cb = document.createElement('input');
      cb.type = 'checkbox';
      cb.checked = !!doc[f.key].show;
      cb.onchange = () => { doc[f.key].show = cb.checked; draw(); };
      label.append(cb, ' ', f.label);
      const pos = document.createElement('small');
      pos.textContent = `(${doc[f.key].x}, ${doc[f.key].y})`;
      row.append(label, pos);
      host.append(row);
    }
  }

  function syncInspector() {
    $('name').value = doc.name;
    $('scale').value = doc.scale;
    $('scale').nextElementSibling.textContent = doc.scale + '%';
    $('motion').value = doc.motion;
    $('colors').children[0].classList.toggle('active', !doc.dark);
    $('colors').children[1].classList.toggle('active', doc.dark);
    buildTiles();
    buildFields();
    draw();
  }

  // Drag artwork or status overlays directly on the 128x64 OLED canvas.
  function canvasPoint(e) {
    const rect = canvas.getBoundingClientRect();
    return [
      Math.round((e.clientX - rect.left) * W / rect.width),
      Math.round((e.clientY - rect.top) * H / rect.height),
    ];
  }
  canvas.onpointerdown = e => {
    const [x, y] = canvasPoint(e);
    for (const f of FIELD_META) {
      const cfg = doc[f.key];
      if (cfg.show && x >= cfg.x && x <= cfg.x + 48 && y >= cfg.y && y <= cfg.y + 11) {
        drag = {target: cfg, ox: x - cfg.x, oy: y - cfg.y, maxX: W - 16, maxY: H - 9};
        canvas.setPointerCapture(e.pointerId);
        return;
      }
    }
    const [aw, ah] = artSize();
    drag = {target: doc.art, ox: x - doc.art.x, oy: y - doc.art.y, maxX: W - Math.min(aw, 16), maxY: H - Math.min(ah, 16)};
    canvas.setPointerCapture(e.pointerId);
  };
  canvas.onpointermove = e => {
    if (!drag) return;
    const [x, y] = canvasPoint(e);
    drag.target.x = Math.max(0, Math.min(drag.maxX, x - drag.ox));
    drag.target.y = Math.max(0, Math.min(drag.maxY, y - drag.oy));
    buildFields();
    draw();
  };
  canvas.onpointerup = () => { drag = null; };

  $('name').oninput = () => { doc.name = $('name').value; };
  $('scale').oninput = () => { doc.scale = Number($('scale').value); $('scale').nextElementSibling.textContent = doc.scale + '%'; draw(); };
  $('motion').onchange = () => { doc.motion = $('motion').value; draw(); };
  $('colors').children[0].onclick = () => { doc.dark = false; syncInspector(); };
  $('colors').children[1].onclick = () => { doc.dark = true; syncInspector(); };
  $('reset').onclick = () => {
    FIELD_META.forEach(f => { doc[f.key] = {...f.def}; });
    doc.art = {x: 56, y: 4};
    syncInspector();
  };
  $('zoom').onclick = () => {
    zoom2x = !zoom2x;
    canvas.classList.toggle('small', !zoom2x);
    $('zoom').textContent = zoom2x ? '2× 放大' : '1× 原大';
  };
  $('play').onclick = () => {
    playing = !playing;
    $('play').textContent = playing ? '暂停' : '播放';
  };
  for (const id of ['conn', 'layer', 'wpm', 'batL', 'batR']) {
    $(id).oninput = () => {
      if (id === 'batL' || id === 'batR') $(id).nextElementSibling.textContent = $(id).value + '%';
      draw();
    };
  }
  $('batL').nextElementSibling.textContent = $('batL').value + '%';
  $('batR').nextElementSibling.textContent = $('batR').value + '%';

  $('upload').onclick = () => $('imageFile').click();
  $('imageFile').onchange = async e => {
    const file = e.target.files[0]; e.target.value = '';
    if (!file) return;
    try {
      const bmp = await createImageBitmap(file);
      const c = document.createElement('canvas'); c.width = 64; c.height = 48;
      const g = c.getContext('2d');
      g.fillStyle = '#fff'; g.fillRect(0, 0, 64, 48);
      const r = Math.min(64 / bmp.width, 48 / bmp.height);
      const dw = Math.round(bmp.width * r), dh = Math.round(bmp.height * r);
      g.drawImage(bmp, Math.floor((64 - dw) / 2), Math.floor((48 - dh) / 2), dw, dh);
      const data = g.getImageData(0, 0, 64, 48).data;
      const rows = [];
      for (let y = 0; y < 48; y++) {
        let s = '';
        for (let x = 0; x < 64; x++) {
          const i = (y * 64 + x) * 4;
          const lum = 0.299 * data[i] + 0.587 * data[i + 1] + 0.114 * data[i + 2];
          s += (data[i + 3] > 64 && lum < 140) ? '#' : '.';
        }
        rows.push(s);
      }
      doc.bits = [rows];
      buildTiles(); draw();
      toast('图片已载入');
    } catch { toast('无法解析图片'); }
  };

  $('save').onclick = () => {
    const list = JSON.parse(localStorage.getItem(STORE) || '[]');
    const item = {...doc, savedAt: Date.now()};
    const idx = list.findIndex(x => x.name === item.name);
    if (idx >= 0) list[idx] = item; else list.unshift(item);
    localStorage.setItem(STORE, JSON.stringify(list.slice(0, 20)));
    toast('已保存到本地主题库');
  };
  $('library').onclick = () => {
    const list = JSON.parse(localStorage.getItem(STORE) || '[]');
    const box = $('saved'); box.replaceChildren();
    if (!list.length) box.textContent = '暂无保存的 Dongle 主题';
    list.forEach(item => {
      const b = document.createElement('button');
      b.textContent = item.name || '未命名主题';
      b.onclick = () => { doc = {...defaultState(), ...item}; syncInspector(); $('files').close(); };
      box.append(b);
    });
    $('files').showModal();
  };
  $('close-files').onclick = () => $('files').close();
  $('export').onclick = () => {
    window.shareTheme(new Blob([JSON.stringify(doc, null, 2)], {type: 'application/json'}), (doc.name || 'offsetkey-dongle') + '.json');
  };

  $('presets').querySelectorAll('button').forEach(btn => {
    btn.onclick = () => {
      $('presets').querySelectorAll('button').forEach(b => b.classList.toggle('active', b === btn));
      $('device-action').value = btn.dataset.theme === '2' ? 'upload' : btn.dataset.theme;
    };
  });

  // BLE upload & theme pick dialog
  const dialog = $('device'), writeBtn = $('write-device'), closeBtn = $('end-device');
  const cancelBtn = $('cancel-device'), bar = $('transfer'), statusEl = $('device-result');
  const delay = ms => new Promise(r => setTimeout(r, ms));

  function bluetoothRPC(io, server) {
    return async req => {
      for (let offset = 0, i = 0; offset < req.length; offset += 19, i++) {
        if (cancelled) throw Error('已取消操作');
        if (!server.connected) throw Error('蓝牙已断开');
        const bytes = req.subarray(offset, offset + 19);
        const part = new Uint8Array(1 + bytes.length);
        part[0] = i | (offset ? 0 : 128) | (offset + bytes.length === req.length ? 64 : 0);
        part.set(bytes, 1);
        await io.writeValueWithResponse(part);
      }
      const until = Date.now() + 7000;
      for (let wait = 40; Date.now() < until; wait = Math.min(200, wait + 40)) {
        await delay(wait);
        if (!server.connected) throw Error('蓝牙已断开');
        const raw = await io.readValue();
        const ack = new Uint8Array(raw.buffer, raw.byteOffset, raw.byteLength);
        if (ack.length !== 20) throw Error('蓝牙应答长度有误');
        if (ack.some(Boolean)) return ack;
        if (cancelled) throw Error('已取消操作');
      }
      throw Error('未收到 Dongle 应答，请重试');
    };
  }

  $('install').onclick = () => {
    bar.value = 0; statusEl.textContent = ''; statusEl.className = '';
    dialog.showModal();
  };
  closeBtn.onclick = () => { if (!busy) dialog.close(); };
  cancelBtn.onclick = () => { cancelled = true; cancelBtn.disabled = true; };

  writeBtn.onclick = async () => {
    if (busy) return;
    busy = writeBtn.disabled = closeBtn.disabled = true;
    cancelled = cancelBtn.disabled = false;
    bar.value = 0; statusEl.className = '';
    let device;
    const msg = (s, v) => { statusEl.textContent = s; if (v != null) bar.value = v; };
    try {
      msg('正在连接 Offsetkey Link…', 2);
      device = await window.pickLink(false);
      const server = await device.gatt.connect();
      const svc = await server.getPrimaryService(SERVICE);
      const io = await svc.getCharacteristic(CHAR);
      const send = bluetoothRPC(io, server);

      const call = async (op, crc, pos, data = []) => {
        const req = new Uint8Array(11 + data.length);
        const view = new DataView(req.buffer);
        req.set([86, 84, 1, op, 0]);
        view.setUint32(5, crc, true);
        view.setUint16(9, pos, true);
        req.set(data, 11);
        const ack = await send(req);
        if (!ack || ack.length < 20 || !req.subarray(0, 11).every((x, i) => x === ack[i])) {
          throw Error('设备未识别 Offsetkey Dongle 主题协议');
        }
        if (ack[16] !== 2 || ack[18] !== 2) {
          throw Error('当前连接的不是 Offsetkey Dongle，请确认键盘型号');
        }
        if (ack[11]) throw Error(ERRORS[ack[11]] || ('设备错误 #' + ack[11]));
        return ack;
      };

      const info = await call(0, 0, 0);
      const chunkSize = info[17] || 40;
      const act = $('device-action').value;
      if (act !== 'upload') {
        await call(6, 0, Number(act));
        msg('Dongle 已切换到 ' + $('device-action').selectedOptions[0].textContent, 100);
        return;
      }

      const {body, crc} = packCustomTheme();
      msg(`正在传输 128×64 主题（${body[3]} 帧）…`, 8);
      await call(1, crc, body.length);
      for (let i = 0; i < body.length; i += chunkSize) {
        const chunk = body.subarray(i, i + chunkSize);
        await call(2, crc, i, chunk);
        msg(`已传输 ${Math.min(i + chunk.length, body.length)} / ${body.length} 字节`, 10 + 78 * (i + chunk.length) / body.length);
      }
      msg('正在校验并写入 Dongle 闪存…', 90);
      await call(3, crc, body.length);
      await call(4, crc, body.length);
      await call(5, crc, 0);
      msg('自定义 128×64 主题已保存并应用到 Offsetkey Dongle！', 100);
    } catch (e) {
      statusEl.className = 'fail';
      statusEl.textContent = e?.message || String(e);
    } finally {
      if (device?.gatt) await device.gatt.disconnect().catch(() => {});
      busy = writeBtn.disabled = closeBtn.disabled = false;
      cancelBtn.disabled = true;
    }
  };

  syncInspector();
  setInterval(() => { if (playing) { frame++; draw(); } }, 280);
})();
