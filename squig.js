/* squig.js — ambil kurva pengukuran IEM ASLI dari jaringan squig.link, langsung dari browser.
 * Tidak ada kurva bawaan/karangan: kalau unduhan gagal, tidak ada yang diisi. Data milik reviewer masing-masing.
 * Alur: squigsites.json -> <situs>/data/phone_book.json -> data/<file> L.txt & R.txt */
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory(require('./iem_profile.js'));
  else { const api = factory(root.KnightProfile); root.KnightSquig = api; if (typeof document !== 'undefined') api.mount(document); }
})(typeof self !== 'undefined' ? self : this, function (P) {
  'use strict';
  const REGISTRY = 'https://squig.link/squigsites.json';

  function siteRoot(s) {
    if (s.urlType === 'root') return 'https://squig.link';
    if (s.urlType === 'altDomain') return String(s.altDomain || '').replace(/\/+$/, '');
    const u = encodeURIComponent(s.username || '');
    return s.urlType === 'subdomain' ? 'https://' + u + '.squig.link' : 'https://squig.link/lab/' + u;
  }
  function listDbs(sites) {
    const out = [];
    for (const s of Array.isArray(sites) ? sites : []) for (const d of s.dbs || []) {
      if (!/iem/i.test(d.type || '')) continue;
      let folder = d.folder || '/'; if (!folder.startsWith('/')) folder = '/' + folder; if (!folder.endsWith('/')) folder += '/';
      const base = siteRoot(s) + folder;
      if (base.startsWith('https://')) out.push({ reviewer: String(s.name || s.username), base });
    }
    return out;
  }
  const norm = (t) => String(t).toLowerCase().replace(/[^a-z0-9]+/g, ' ').trim();
  function findModels(book, query) {
    const words = norm(query).split(' ').filter(Boolean), out = [];
    if (!words.length) return out;
    for (const b of Array.isArray(book) ? book : []) for (const ph of (b && b.phones) || []) {
      const name = typeof ph === 'string' ? ph : [].concat(ph.name)[0];
      if (!name) continue;
      const full = b.name + ' ' + name, hay = norm(full + ' ' + (b.suffix || ''));
      if (!words.every((w) => hay.includes(w))) continue;
      const files = [].concat((typeof ph === 'object' && ph.file) || full);
      files.forEach((file) => out.push({ label: files.length > 1 ? full + ' [' + file + ']' : full, model: full, file: String(file) }));
    }
    return out;
  }
  // Ekspor REW bisa puluhan ribu baris: saring baris angka lalu jarangkan sebelum di-parse.
  function parseFr(text) {
    let ln = String(text).split(/\r\n|\r|\n/).filter((x) => /^\s*[\d.]/.test(x));
    const step = Math.ceil(ln.length / 1500);
    if (step > 1) ln = ln.filter((_, i) => i % step === 0);
    return P.cleanPoints(P.parsePoints(ln.join('\n')).points).points;
  }
  function average(a, b) {
    return a.map((p) => { const v = P.interpDb(b, p.f); return v === null ? null : { f: p.f, db: (p.db + v) / 2 }; }).filter(Boolean);
  }
  async function getText(fetchFn, url) {
    const ac = typeof AbortController === 'function' ? new AbortController() : null;
    const tm = ac ? setTimeout(() => ac.abort(), 8000) : null;
    try {
      const r = await fetchFn(url, ac ? { signal: ac.signal } : {});
      if (!r.ok) throw new Error('HTTP ' + r.status);
      return await r.text();
    } finally { if (tm) clearTimeout(tm); }
  }
  async function fetchCurve(fetchFn, db, file) {
    const got = [];
    for (const ch of ['L', 'R']) {
      try {
        const pts = parseFr(await getText(fetchFn, db.base + 'data/' + encodeURIComponent(file + ' ' + ch + '.txt')));
        if (pts.length >= 24) got.push({ ch, pts });
      } catch (e) { /* kanal ini tidak ada */ }
    }
    if (!got.length) throw new Error('file pengukuran tidak bisa diunduh dari situs ini');
    return got.length === 2 ? { points: average(got[0].pts, got[1].pts), channels: 'L+R' } : { points: got[0].pts, channels: got[0].ch };
  }
  // Cari di semua database IEM, 6 sekaligus. books = cache di memori.
  async function search(fetchFn, dbs, query, books, onProgress) {
    const hits = []; let next = 0, done = 0, failed = 0;
    const worker = async () => {
      while (next < dbs.length) {
        const db = dbs[next++];
        try {
          if (!books.has(db.base)) books.set(db.base, JSON.parse(await getText(fetchFn, db.base + 'data/phone_book.json')));
          findModels(books.get(db.base), query).forEach((m) => hits.push({ db, ...m }));
        } catch (e) { failed++; }
        if (onProgress) onProgress(++done, dbs.length);
      }
    };
    await Promise.all([0, 1, 2, 3, 4, 5].map(worker));
    hits.sort((a, b) => a.label.localeCompare(b.label) || a.db.reviewer.localeCompare(b.db.reviewer));
    return { hits, failed };
  }

  function mount(doc, fetchFn) {
    const box = doc.getElementById('squigBox');
    if (!box || !P) return;
    fetchFn = fetchFn || ((u, o) => fetch(u, o));
    const el = (tag, text) => { const e = doc.createElement(tag); if (text) e.textContent = text; box.appendChild(e); return e; };
    el('div', 'Cari kurva asli di squig.link (perlu internet)').className = 'ctrl-name';
    const q = el('input'); q.type = 'text'; q.placeholder = 'Nama IEM, mis. merek + tipe';
    q.style.cssText = 'width:100%;box-sizing:border-box;background:#000;color:#fff;border:1px solid #fff;padding:8px;min-height:40px;font:inherit;text-transform:none';
    const btn = el('button', 'CARI KURVA'); btn.type = 'button'; btn.className = 'btn btn-sm';
    const sel = el('select'); sel.style.cssText = 'width:100%;display:none;background:#000;color:#fff;min-height:44px';
    const info = el('div'); info.style.textTransform = 'none';
    const books = new Map(); let dbs = null, hits = [], busy = false;
    const set = (id, v) => { const e = doc.getElementById(id); if (!e) return; if (e.type === 'checkbox') e.checked = v; else e.value = v;
      e.dispatchEvent(new doc.defaultView.Event('input')); };
    btn.onclick = async () => {
      if (busy) return;
      if (norm(q.value).length < 3) { info.textContent = 'Ketik minimal 3 huruf/angka.'; return; }
      busy = true; sel.style.display = 'none'; info.textContent = 'Mengambil daftar reviewer…';
      try {
        if (!dbs) { const d = listDbs(JSON.parse(await getText(fetchFn, REGISTRY))); if (!d.length) throw new Error('daftar reviewer kosong'); dbs = d; }
        const r = await search(fetchFn, dbs, q.value, books, (n, t) => { info.textContent = 'Mencari… ' + n + '/' + t + ' database'; });
        hits = r.hits.slice(0, 100);
        sel.innerHTML = '';
        ['Pilih hasil…'].concat(hits.map((h) => h.label + ' — ' + h.db.reviewer)).forEach((t, i) => {
          const o = doc.createElement('option'); o.value = String(i - 1); o.textContent = t; sel.appendChild(o);
        });
        sel.style.display = hits.length ? 'block' : 'none';
        info.textContent = r.hits.length + ' hasil' + (r.hits.length > 100 ? ' (ditampilkan 100, persempit nama)' : '')
          + (r.failed ? '. ' + r.failed + ' database tidak bisa dibaca.' : '.');
      } catch (e) { info.textContent = 'Gagal: ' + e.message + '. Tidak ada data yang diisi.'; }
      busy = false;
    };
    sel.onchange = async () => {
      const h = hits[Number(sel.value)];
      if (!h || busy) return;
      busy = true; info.textContent = 'Mengunduh…';
      try {
        const c = await fetchCurve(fetchFn, h.db, h.file);
        set('aiProfMeas', c.points.map((p) => p.f.toFixed(1) + ', ' + p.db.toFixed(2)).join('\n'));
        set('aiProfIem', h.model.slice(0, P.LIM.iem));
        set('aiProfSource', ('squig.link: ' + h.db.reviewer).slice(0, P.LIM.source));
        set('aiProfMeasOk', false);
        info.textContent = 'Sumber: reviewer ' + h.db.reviewer + ' (' + h.db.base + '), kanal ' + c.channels
          + '. Cek nama IEM lalu centang konfirmasi. Alat ukur tiap reviewer bisa beda: target harus cocok dengan alatnya.';
      } catch (e) { info.textContent = 'Gagal: ' + e.message + '. Tidak ada data yang diisi.'; }
      busy = false;
    };
  }
  return { REGISTRY, siteRoot, listDbs, findModels, parseFr, average, fetchCurve, search, mount };
});
