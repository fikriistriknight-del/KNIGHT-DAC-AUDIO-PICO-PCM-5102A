// newyear.js — fitur rahasia Tahun Baru. Buka: Info Knight (logo) lalu ketuk teks versi 5 kali.
// Tahun berikutnya cukup tambah satu baris di SPECIALS (dan video OLED-nya di firmware).
(function () {
  'use strict';
  const SPECIALS = [{ year: 2027, title: 'New Year New Me', src: './special-2027.mp4' }];
  const ver = document.getElementById('kdAboutVer');
  if (!ver) return;
  const send = (c) => { const k = window.__kd; if (k && k.isConnected()) k.sendCmd(c); };
  let taps = 0, last = 0, box = null;
  function close() {
    if (!box) return;
    box.querySelector('video').pause();
    send('VID STOP');
    box.remove(); box = null;
  }
  function open() {
    if (box) return;
    box = document.createElement('div');
    box.style.cssText = 'position:fixed;inset:0;z-index:9999;background:rgba(0,0,0,.92);display:flex;flex-direction:column;gap:12px;align-items:center;justify-content:center;padding:16px;color:#fff';
    const v = document.createElement('video');
    v.controls = true; v.playsInline = true; v.style.cssText = 'max-width:100%;max-height:70vh';
    v.addEventListener('playing', () => send('VID PLAY ' + Math.round(v.currentTime * 1000)));
    ['pause', 'waiting', 'ended'].forEach((e) => v.addEventListener(e, () => send('VID STOP')));
    const bar = document.createElement('div');
    bar.style.cssText = 'display:flex;gap:8px;flex-wrap:wrap;justify-content:center';
    const btn = (t, f) => { const b = document.createElement('button'); b.type = 'button'; b.textContent = t; b.style.cssText = 'padding:8px 16px'; b.onclick = f; bar.appendChild(b); };
    const play = (s) => { v.src = s.src; const p = v.play(); if (p) p.catch(() => {}); };
    SPECIALS.forEach((s) => btn(s.year + ' • ' + s.title, () => play(s)));
    btn('Tutup', close);
    box.append(v, bar);
    document.body.appendChild(box);
    play(SPECIALS[SPECIALS.length - 1]);
  }
  ver.addEventListener('click', () => {
    const now = Date.now();
    taps = now - last < 1500 ? taps + 1 : 1; last = now;
    if (taps >= 5) { taps = 0; const c = document.getElementById('kdAboutClose'); if (c) c.click(); open(); }
  });
})();
