// kad_oled.js (0.8.1): atur layar maskot, kirim baterai HP, dan baca Audio Detection.
(function () {
  const kd = window.__kd, box = document.getElementById('mkBox');
  if (!kd || !box) return;
  const ITEMS = [[1, 'Kosong'], [2, 'Preset'], [3, 'Sample rate'], [4, 'Volume'], [5, 'Baterai HP (%)'], [6, 'Status'],
    [7, 'Keluaran'], [8, 'Bit'], [9, 'Beban DSP'], [10, 'Clock CPU'], [11, 'Audio Detection']];
  let kadOn = false, batt = null;
  const el = (tag, text) => { const e = document.createElement(tag); if (text) e.textContent = text; box.appendChild(e); return e; };
  const sel = (label, opts) => {
    el('div', label);
    const s = el('select'); s.className = 'btn btn-sm'; s.style.width = '100%';
    opts.forEach((o) => { const x = document.createElement('option'); x.value = o[0]; x.textContent = o[1]; s.appendChild(x); });
    return s;
  };
  const send = (line) => { if (!kd.isConnected()) { kd.showToast('Hubungkan DAC dulu'); return; } kd.sendCmd(line); };
  const mode = sel('Tampilan maskot', [['BESAR', 'Maskot besar'], ['KECIL', 'Maskot kecil + tampilan biasa'], ['OFF', 'Tanpa maskot']]);
  const side = sel('Posisi maskot', [['KIRI', 'Kiri'], ['KANAN', 'Kanan']]);
  const rows = [1, 2, 3, 4].map((n) => sel('Baris ' + n, ITEMS));
  mode.onchange = side.onchange = () => send('OLED MASKOT ' + mode.value + ' ' + side.value);
  rows.forEach((r) => { r.onchange = () => send('OLED MROWS ' + rows.map((x) => x.value).join(' ')); });
  const tin = document.createElement('input');
  tin.type = 'text'; tin.maxLength = 40; tin.placeholder = 'Ketik teks untuk layar OLED';
  const tbtn = el('button', 'Tampilkan teks'); tbtn.type = 'button'; tbtn.className = 'btn btn-sm';
  tbtn.onclick = () => send(('OLED TEKS ' + tin.value.replace(/[^\x20-\x7e]/g, '')).trim());
  const tdel = el('button', 'Hapus teks'); tdel.type = 'button'; tdel.className = 'btn btn-sm';
  tdel.onclick = () => { tin.value = ''; send('OLED TEKS'); };
  box.append(tin, tbtn, tdel);
  const binfo = el('div', 'Baterai HP: menunggu');
  const kbtn = el('button', 'Audio Detection: OFF'); kbtn.type = 'button'; kbtn.className = 'btn btn-sm';
  kbtn.onclick = () => send('KAD ' + (kadOn ? 'OFF' : 'ON'));
  const kinfo = el('div', 'Aktifkan hanya bila rangkaian TDA1308 ke GP26/GP27 sudah terpasang.');

  let scOn = false;
  const sbtn = el('button', 'Osiloskop: OFF'); sbtn.type = 'button'; sbtn.className = 'btn btn-sm';
  sbtn.onclick = () => {
    if (!scOn && !kadOn) { kd.showToast('Nyalakan Audio Detection dulu'); return; }
    send('SCOPE ' + (scOn ? 'OFF' : 'ON'));
  };
  const cv = el('canvas'); cv.width = 320; cv.height = 160; cv.style.width = '100%'; cv.style.display = 'none'; cv.style.background = '#000';
  const sinfo = el('div');
  const drawScope = (m) => {
    const g = cv.getContext && cv.getContext('2d'); if (!g || !m.l || !m.r) return;
    const top = Math.max(50, ...m.l.map(Math.abs), ...m.r.map(Math.abs));
    g.clearRect(0, 0, 320, 160);
    [[m.l, 40, '#fff'], [m.r, 120, '#6cf']].forEach(([v, mid, color]) => {
      g.strokeStyle = color; g.beginPath();
      v.forEach((y, i) => g[i ? 'lineTo' : 'moveTo'](i * 320 / (v.length - 1), mid - y * 36 / top));
      g.stroke();
    });
    sinfo.textContent = 'Atas kiri, bawah kanan. ' + (m.us / 1000).toFixed(1) + ' ms, skala ±' + top + ' mV di pin ADC.';
  };
  kd.on('scope', (m) => {
    scOn = !!m.on; sbtn.textContent = 'Osiloskop: ' + (scOn ? 'ON' : 'OFF');
    cv.style.display = scOn ? 'block' : 'none';
    if (scOn) drawScope(m); else sinfo.textContent = '';
  });
  setInterval(() => { if (scOn && kd.isConnected() && !document.hidden && box.offsetParent) kd.sendCmd('SCOPE', true); }, 300);

  const sendBatt = () => { if (batt && kd.isConnected()) kd.sendCmd('BATT ' + Math.round(batt.level * 100), true); };
  if (navigator.getBattery) {
    navigator.getBattery().then((b) => {
      batt = b;
      const show = () => { binfo.textContent = 'Baterai HP: ' + Math.round(b.level * 100) + '% (dikirim selama web ini tersambung)'; sendBatt(); };
      b.addEventListener('levelchange', show); show();
    }).catch(() => { binfo.textContent = 'Baterai HP: tidak bisa dibaca browser ini'; });
  } else binfo.textContent = 'Baterai HP: tidak didukung browser ini';

  kd.on('oled', (m) => {
    if (!Array.isArray(m.mkl)) return;
    mode.value = ['BESAR', 'KECIL', 'OFF'][m.mk] || 'BESAR';
    side.value = m.mkr ? 'KANAN' : 'KIRI';
    rows.forEach((r, i) => { r.value = String(m.mkl[i]); });
  });
  kd.on('kad', (m) => {
    kadOn = !!m.on;
    kbtn.textContent = 'Audio Detection: ' + (kadOn ? 'ON' : 'OFF');
    if (!kadOn && scOn) kd.sendCmd('SCOPE', true);
    const f = [[1, 'tidak ada sinyal'], [2, 'clipping'], [4, 'noise saat senyap']].filter((x) => m.fault & x[0]).map((x) => x[1]);
    if (kadOn) kinfo.textContent = (!m.hw && !f.length) ? 'Rangkaian tidak terbaca (bias 1,65 V tidak ada).'
      : 'Kiri ' + m.l + ' mV, kanan ' + m.r + ' mV. ' + (f.length ? 'CEK: ' + f.join(', ') : 'Normal');
  });
  let was = false;
  setInterval(() => {
    const on = kd.isConnected();
    if (on && !was) { kd.sendCmd('GET_OLED', true); kd.sendCmd('KAD', true); kd.sendCmd('SCOPE', true); sendBatt(); }
    was = on;
    if (on && kadOn && !document.hidden && box.offsetParent) kd.sendCmd('KAD', true);
  }, 2000);
  setInterval(sendBatt, 60000);
})();
