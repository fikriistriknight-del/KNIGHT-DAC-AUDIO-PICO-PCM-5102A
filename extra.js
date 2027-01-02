// 0.9.3: cek versi, setelan OLED ikut backup, galeri ekspresi, statistik dengar.
(() => {
  const kd = window.__kd, main = document.querySelector('main'), knight = window.__knight;
  if (!kd || !main) return;
  const mine = (document.querySelector('meta[name="kd-version"]') || {}).content || '';
  const bar = document.createElement('button');
  bar.type = 'button'; bar.hidden = true;
  bar.style.cssText = 'display:block;width:100%;padding:10px;margin:6px 0;border:1px solid currentColor;border-radius:10px;background:transparent;color:inherit';
  main.prepend(bar);

  // Versi baru di server
  let newer = '';
  const check = async () => {
    if (!('serviceWorker' in navigator)) return;
    try {
      const t = await (await fetch('./index.html?v=' + Date.now(), { cache: 'no-store' })).text();
      const m = t.match(/name="kd-version" content="([^"]+)"/);
      if (m && m[1] !== mine) { newer = m[1]; bar.textContent = 'Versi ' + newer + ' tersedia, ketuk untuk memuat ulang'; bar.hidden = false; }
    } catch (e) { /* offline */ }
  };
  bar.onclick = () => { if (newer) location.reload(); };
  document.addEventListener('visibilitychange', () => { if (!document.hidden) check(); });
  check();

  // Beda versi web dan firmware; setelan OLED ikut masuk file backup
  let asked = false;
  kd.on('stateSynced', (s) => {
    if (!newer && s.ver) {
      bar.hidden = s.ver === mine;
      bar.textContent = 'Web ' + mine + ', firmware ' + s.ver + ': versinya beda';
    }
    if (!asked) { asked = true; setTimeout(() => kd.sendCmd('OLED GET'), 500); }
  });
  kd.on('conn', (c) => { if (!c.on) asked = false; });
  kd.on('oled', (m) => { kd.getState().oledCfg = m; });
  const LAY = ['CLASSIC', 'VUPEAK', 'ANALYZER', 'INFO', 'SYSTEM', 'COMPACT', 'CUSTOM'], REF = ['NORMAL', 'ECO', 'FAST'];
  const file = document.getElementById('fileImport');
  if (file) file.addEventListener('change', async () => {
    const f = file.files[0];
    if (!f) return;
    try {
      const o = JSON.parse(await f.text()).oledCfg;
      if (!o || !kd.isConnected()) return;
      const cmds = ['LAYOUT ' + LAY[o.lay], 'TIMEOUT ' + o.dim + ' ' + o.slp, 'CYCLE ' + o.cyc, 'PAGES ' + o.pg, 'INFO ' + o.inf, 'SENS ' + o.sens, 'REFRESH ' + REF[o.ref]];
      if (Array.isArray(o.cus)) cmds.push('CUSTOM ' + o.cus.join(' '));
      cmds.forEach((c, i) => setTimeout(() => kd.sendCmd('OLED ' + c), 3000 + i * 150));
    } catch (e) { /* file rusak sudah ditangani pemulih utama */ }
  });

  const panel = (title) => {
    const d = document.createElement('details'), s = document.createElement('summary');
    s.textContent = title; d.style.margin = '8px 0'; d.append(s); main.append(d); return d;
  };

  // Galeri
  if (knight) {
    const grid = document.createElement('div');
    grid.style.cssText = 'display:grid;grid-template-columns:repeat(auto-fill,64px);gap:8px;justify-content:center;margin-top:8px';
    for (let i = 0; i < knight.N; i++) {
      const b = document.createElement('button');
      b.type = 'button'; b.setAttribute('aria-label', 'Ekspresi ' + (i + 1));
      b.style.cssText = 'width:64px;height:64px;border:0;border-radius:8px;image-rendering:pixelated;background:#000 url(' + knight.SHEET + ') ' + (i * 100 / (knight.N - 1)) + '% 0/' + knight.N * 100 + '% 100%';
      b.onclick = () => knight.show(i);
      grid.append(b);
    }
    panel('Galeri ekspresi Knight').append(grid);
  }

  // Statistik: dihitung hanya saat web terbuka, tersambung, dan audio jalan
  const KEY = 'kd.stats', out = document.createElement('div'), stats = panel('Statistik dengar');
  stats.append(out);
  let data = {};
  try { data = JSON.parse(localStorage.getItem(KEY)) || {}; } catch (e) {}
  let last = 0, unsaved = 0;
  const day = () => { const d = new Date(); return d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0') + '-' + String(d.getDate()).padStart(2, '0'); };
  const draw = () => {
    const keys = Object.keys(data).sort().reverse().slice(0, 7);
    out.textContent = '';
    (keys.length ? keys : [day()]).forEach((k) => {
      const p = document.createElement('p'), m = Math.floor((data[k] || 0) / 60);
      p.textContent = k + ': ' + Math.floor(m / 60) + ' jam ' + (m % 60) + ' menit';
      out.append(p);
    });
  };
  kd.on('vu', (m) => {
    const now = Date.now(), dt = last ? Math.min(now - last, 1000) / 1000 : 0;
    last = now;
    if (!m.act || m.mute) return;
    data[day()] = (data[day()] || 0) + dt; unsaved += dt;
    if (unsaved >= 10) { unsaved = 0; try { localStorage.setItem(KEY, JSON.stringify(data)); } catch (e) {} }
  });
  stats.addEventListener('toggle', draw);
})();
