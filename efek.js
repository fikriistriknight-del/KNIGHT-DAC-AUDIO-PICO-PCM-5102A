// Langkah 4: kartu efek suara. Firmware memegang status; dibaca lewat perintah FX.
(function () {
  const kd = window.__kd, box = document.getElementById('fx5Box');
  if (!kd || !box) return;
  const FX = [['AVOL', 'Auto Volume'], ['MICRO', 'Micro-Detail (perlu Night Mode)'], ['LOUD', 'Loudness (ikut volume HP)'],
    ['TRANS', 'Transient'], ['WIDE', 'Widener'], ['MONO', 'Mono Check']];
  const GEN = ['OFF', 'PINK', 'SWEEP', 'L', 'R', 'PHASE'];
  let bits = 0, gen = 0;
  let seen = false, tries = 0;            // firmware lama tidak mengenal FX: berhenti bertanya setelah 2x tanpa jawaban
  const ask = () => { if (!kd.isConnected() || (!seen && tries >= 2)) return; tries++; kd.sendCmd('FX', true); };
  kd.on('conn', () => { seen = false; tries = 0; });
  const mk = (label, fn) => {
    const b = document.createElement('button');
    b.type = 'button'; b.className = 'btn btn-sm'; b.style.margin = '3px'; b.textContent = label;
    b.onclick = () => { if (!kd.isConnected()) { kd.showToast('Hubungkan DAC dulu'); return; } fn(); ask(); };
    box.appendChild(b); return b;
  };
  const fb = FX.map((f, i) => mk(f[1], () => kd.sendCmd(f[0] + ((bits >> i) & 1 ? ' OFF' : ' ON'))));
  const note = document.createElement('div');
  note.textContent = 'Nada uji (tidak perlu memutar musik; volume kecil; mati sendiri 60 detik):';
  box.appendChild(note);
  const gb = GEN.map((g) => mk(g, () => kd.sendCmd('GEN ' + g)));
  const label = (t) => { const d = document.createElement('div'); d.textContent = t; box.appendChild(d); };
  label('Mode suara (mengganti EQ preset yang aktif):');
  ['FLAT', 'SANTAI', 'BASS', 'VOKAL'].forEach((m) => mk(m, () => kd.sendCmd('MODE ' + m)));
  label('Auto play setelah reset karena crash:');
  const ap = document.createElement('select');
  [0, 3, 5, 10, 15, 30, 60].forEach((v) => ap.add(new Option(v ? v + ' detik' : 'OFF', v)));
  ap.onchange = () => { if (!kd.isConnected()) { kd.showToast('Hubungkan DAC dulu'); return; } kd.sendCmd('AUTOPLAY ' + ap.value); };
  box.appendChild(ap);
  kd.on('autoplay', (m) => { ap.value = String(m.s | 0); });
  kd.on('conn', () => setTimeout(() => { if (kd.isConnected()) kd.sendCmd('AUTOPLAY', true); }, 1500));
  const draw = () => {
    fb.forEach((b, i) => { const on = !!((bits >> i) & 1); b.textContent = FX[i][1] + (on ? ': ON' : ': OFF'); b.classList.toggle('active', on); });
    gb.forEach((b, i) => b.classList.toggle('active', i === gen));
  };
  kd.on('fx5', (m) => { seen = true; bits = m.b | 0; gen = m.g | 0; draw(); });
  draw();
  setInterval(() => { if (!document.hidden && box.offsetParent) ask(); }, 2000);
})();
