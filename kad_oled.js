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
  const binfo = el('div', 'Baterai HP: menunggu');
  const kbtn = el('button', 'Audio Detection: OFF'); kbtn.type = 'button'; kbtn.className = 'btn btn-sm';
  kbtn.onclick = () => send('KAD ' + (kadOn ? 'OFF' : 'ON'));
  const kinfo = el('div', 'Aktifkan hanya bila rangkaian TDA1308 ke GP26/GP27 sudah terpasang.');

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
    const f = [[1, 'tidak ada sinyal'], [2, 'clipping'], [4, 'noise saat senyap']].filter((x) => m.fault & x[0]).map((x) => x[1]);
    if (kadOn) kinfo.textContent = (!m.hw && !f.length) ? 'Rangkaian tidak terbaca (bias 1,65 V tidak ada).'
      : 'Kiri ' + m.l + ' mV, kanan ' + m.r + ' mV. ' + (f.length ? 'CEK: ' + f.join(', ') : 'Normal');
  });
  let was = false;
  setInterval(() => {
    const on = kd.isConnected();
    if (on && !was) { kd.sendCmd('GET_OLED', true); kd.sendCmd('KAD', true); sendBatt(); }
    was = on;
    if (on && kadOn && !document.hidden && box.offsetParent) kd.sendCmd('KAD', true);
  }, 2000);
  setInterval(sendBatt, 60000);
})();
