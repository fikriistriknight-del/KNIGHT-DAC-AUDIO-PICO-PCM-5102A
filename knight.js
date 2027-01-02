// Kartu Knight: teman interaktif (sentuh, elus, goyang, ngobrol suara lewat AI). Ekspresi ikut ke OLED.
(() => {
  const N = 48, P = 28, SHEET = 'data:image/png;base64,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';
  const M = (i) => P + i;  // pusing terbalik rebahan dicas kepanasan kedinginan pagi malam dadah geli malu marah ngambek bangga terharu curiga ngakak makan ngeteh mikir
  const anchor = document.getElementById('ovEqCard');
  if (!anchor) return;
  const card = document.createElement('div');
  card.className = 'card wide hot'; card.dataset.tab = 'ovw'; card.id = 'knCard';
  card.innerHTML = '<style>#knCard .kn-face{display:block;width:min(100%,340px);aspect-ratio:1;margin:10px auto;border:0;border-radius:24px;image-rendering:pixelated;touch-action:none;cursor:pointer;transition:transform .15s}'
    + '#knCard .kn-say{min-height:3em;text-align:center;font-size:1.05rem;line-height:1.45}#knCard .kn-row{display:flex;gap:8px;margin-top:10px}#knCard input{flex:1;min-width:0;padding:10px;border-radius:12px;border:1px solid #8886;background:transparent;color:inherit}'
    + '@media (prefers-reduced-motion:reduce){#knCard .kn-face{transition:none}}</style>'
    + '<div class="card-head"><span>KNIGHT</span><span class="badge" id="knState">siap</span></div>'
    + '<button type="button" class="kn-face" aria-label="Sentuh atau elus Knight"></button>'
    + '<div class="kn-say" role="status" aria-live="polite">Halo, Master! Elus kepalaku, atau ajak aku ngobrol.</div>'
    + '<form class="kn-row"><button type="button" class="btn btn-sm" id="knMic" aria-pressed="false">Bicara</button><input aria-label="Pesan untuk Knight" placeholder="Tulis ke Knight" maxlength="500"><button class="btn btn-sm">Kirim</button></form>';
  anchor.after(card);
  const q = (s) => card.querySelector(s);
  const face = q('.kn-face'), sayEl = q('.kn-say'), input = q('input'), mic = q('#knMic');
  face.style.background = '#000 url(' + SHEET + ') 0 0/' + N * 100 + '% 100%';
  window.__knight = { SHEET, N, show: (i) => show(i, true) };
  const state = (t) => { q('#knState').textContent = t; };
  let until = 0, timer = 0, busy = false;
  const show = (i, prio) => {
    const now = Date.now();
    if (!prio && now < until) return false;
    until = now + 1500;
    face.style.backgroundPositionX = (i * 100 / (N - 1)) + '%';
    const k = window.__kd; if (k && k.isConnected()) k.sendCmd('MOOD ' + i);
    clearTimeout(timer); timer = setTimeout(() => { face.style.backgroundPositionX = '0%'; }, 4000);
    return true;
  };
  const synth = window.speechSynthesis;
  const speak = (t) => {
    sayEl.textContent = t;
    return; // suara dimatikan
    synth.cancel();
    const u = new SpeechSynthesisUtterance(t);
    u.lang = 'id-ID'; u.pitch = 1.35; u.rate = 1.05;
    u.onstart = () => state('bicara'); u.onend = u.onerror = () => state('siap');
    synth.speak(u);
  };
  const react = (i, lines, prio) => { if (!busy && show(M(i), prio)) speak(lines[Math.floor(Math.random() * lines.length)]); };

  // Sentuhan: letak dan gerakan jari menentukan reaksi.
  let down = null, pokes = [];
  const pos = (e) => { const r = face.getBoundingClientRect(); return { x: (e.clientX - r.left) / r.width, y: (e.clientY - r.top) / r.height }; };
  face.addEventListener('pointerdown', (e) => { down = { p: pos(e), last: pos(e), path: 0 }; face.setPointerCapture(e.pointerId); face.style.transform = 'scale(.96)'; });
  face.addEventListener('pointermove', (e) => {
    if (!down) return;
    const p = pos(e); down.path += Math.hypot(p.x - down.last.x, p.y - down.last.y); down.last = p;
    face.style.transform = 'rotate(' + Math.max(-8, Math.min(8, (p.x - .5) * 16)) + 'deg)';
  });
  face.addEventListener('pointercancel', () => { down = null; face.style.transform = ''; });
  const touch = (p, path) => {
    const now = Date.now(); pokes = pokes.filter((t) => now - t < 3000); pokes.push(now);
    if (pokes.length >= 5) { pokes = []; return react(11, ['Master! Jangan ditoel terus!', 'Hmph, aku ngambek nih.'], true); }
    if (path > .6) return p.y < .5 ? react(14, ['Ehehe, elusan Master bikin nyaman.', 'Terus elus ya, Master.'], true) : react(9, ['Hahaha, geli, Master!'], true);
    if (p.y < .38) return react(13, ['Helm kesatriaku keren kan, Master?', 'Siap menjaga audio Master!'], true);
    if (p.y > .72) return react(17, ['Nyam. Ada camilan, Master?', 'Aku mau ngomong sesuatu... Master hebat.'], true);
    if (p.x < .33 || p.x > .67) return react(10, ['Eh, pipiku jangan dicubit.', 'Aduh, aku jadi malu.'], true);
    return react(15, ['Kenapa lihat-lihat, Master?', 'Awas, mataku jangan dicolok.'], true);
  };
  face.addEventListener('pointerup', (e) => { if (!down) return; const d = down; down = null; face.style.transform = ''; touch(d.p, d.path); });
  face.addEventListener('click', (e) => { if (e.detail === 0) touch({ x: .5, y: .2 }, 0); });

  // Ngobrol: pakai penyedia, model, dan kunci API dari Pengaturan AI.
  const MOODS = { senang: 16, malu: 10, marah: 11, bangga: 13, haru: 14, curiga: 15, mikir: 19 };
  const SYSTEM = 'Kamu Knight, kesatria kecil penjaga DAC Knight-DAC, teman ngobrol pengguna yang kamu panggil Master. Ceria, setia, sedikit jahil. Jawab sebagai Knight dalam bahasa Indonesia santai, maksimal 3 kalimat pendek, tanpa markdown atau emoji karena jawabanmu dibacakan. Awali dengan satu tag suasana: [senang] [malu] [marah] [bangga] [haru] [curiga] [mikir]. Kamu tidak bisa mengubah pengaturan DAC dari sini; untuk itu arahkan Master ke menu chat AI.';
  const history = [];
  async function ask(text) {
    text = text.trim(); if (!text || busy) return;
    const ai = window.__aichat;
    if (!ai) return speak('Modul AI belum termuat, Master. Coba muat ulang halaman.');
    busy = true; state('berpikir'); sayEl.textContent = 'Hmm...'; show(M(19), true);
    const messages = history.concat({ role: 'user', content: text });
    let r;
    try { r = await ai.client.chat({ messages, system: SYSTEM, maxTokens: 600, think: false }); }
    catch (e) { r = { ok: false, text: 'Permintaan gagal.' }; }
    busy = false; state('siap');
    if (!r.ok) { sayEl.textContent = r.text + ' Cek menu Pengaturan AI.'; return; }
    const m = r.text.match(/^\s*\[(\w+)\]\s*/), reply = (m ? r.text.slice(m[0].length) : r.text).replace(/[*_#`]/g, '').trim();
    history.push(messages[messages.length - 1], { role: 'assistant', content: r.text }); history.splice(0, history.length - 8);
    input.value = '';
    show(M(MOODS[m && m[1].toLowerCase()] || 16), true); speak(reply);
  }
  q('form').addEventListener('submit', (e) => { e.preventDefault(); ask(input.value); });

  const SR = window.SpeechRecognition || window.webkitSpeechRecognition;
  let rec = null;
  const micOff = () => { rec = null; mic.textContent = 'Bicara'; mic.setAttribute('aria-pressed', 'false'); };
  mic.addEventListener('click', () => {
    if (rec) { rec.stop(); return; }
    if (!SR) { sayEl.textContent = 'Browser ini belum bisa mengenali suara. Pakai Chrome, atau ketik pesanmu.'; return; }
    if (busy) return;
    if (synth) synth.cancel();
    rec = new SR(); rec.lang = 'id-ID'; rec.interimResults = false;
    rec.onresult = (e) => { input.value = e.results[0][0].transcript; ask(input.value); };
    rec.onerror = (e) => { sayEl.textContent = e.error === 'not-allowed' ? 'Izinkan mikrofon di pengaturan browser dulu, Master.' : 'Aku belum dengar jelas. Tekan Bicara lagi.'; };
    rec.onend = () => { micOff(); if (!busy) state('siap'); };
    try { rec.start(); mic.textContent = 'Berhenti'; mic.setAttribute('aria-pressed', 'true'); state('mendengar'); } catch (e) { micOff(); }
  });

  let hits = [];
  window.addEventListener('devicemotion', (e) => {
    const a = e.accelerationIncludingGravity;
    if (!a || a.x === null || document.hidden || !card.offsetParent) return;
    const now = Date.now(), g = Math.hypot(a.x, a.y, a.z);
    if (g > 18) { hits = hits.filter((t) => now - t < 1000); hits.push(now); if (hits.length >= 3) { hits = []; react(0, ['Waaa, pusing, Master!']); } }
    else if (a.y < -7) react(1, ['Dunianya kebalik!']);
    else if (Math.abs(a.x) > 7.5) react(2, ['Rebahan dulu, ah.']);
  });
  if (navigator.getBattery) navigator.getBattery().then((b) => b.addEventListener('chargingchange', () => { if (b.charging) react(3, ['Asyik, dicas!'], true); }));
  setTimeout(() => { const h = new Date().getHours(); if (h >= 4 && h < 11) show(M(6)); else if (h >= 21 || h < 4) show(M(7)); }, 2000);
})();
