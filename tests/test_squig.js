// Server PALSU meniru format squig.link; tidak membuktikan situs asli bisa diakses (CORS).
const S = require('../squig.js');
let ok = 0, bad = 0;
const t = (c, n) => { if (c) ok++; else { bad++; console.log('GAGAL:', n); } };
const curve = (off) => '* REW\n' + Array.from({ length: 4000 }, (_, i) => (20 * Math.pow(1000, i / 3999)).toFixed(3) + ', ' + (80 + off).toFixed(2) + ', 0').join('\r\n');
const files = {
  'https://a.squig.link/data/phone_book.json': JSON.stringify([{ name: 'Merek', phones: ['Satu', { name: 'Dua', file: ['Dua A', 'Dua B'] }] }]),
  'https://a.squig.link/data/Merek%20Satu%20L.txt': curve(0),
  'https://a.squig.link/data/Merek%20Satu%20R.txt': curve(2),
  'https://a.squig.link/data/Dua%20A%20L.txt': curve(0),
  'https://a.squig.link/data/Dua%20B%20L.txt': '<html>bukan data</html>'
};
const fake = async (u) => ({ ok: u in files, status: u in files ? 200 : 404, text: async () => files[u] });
(async () => {
  const dbs = S.listDbs([{ username: 'a', name: 'Reviewer A', urlType: 'subdomain', dbs: [{ type: 'IEMs', folder: '/' }, { type: 'Headphones', folder: '/hp/' }] },
    { username: 'b', name: 'B', urlType: 'labFolder', dbs: [{ type: 'IEMs', folder: '/' }] }]);
  t(dbs.length === 2 && dbs[1].base === 'https://squig.link/lab/b/', 'daftar db');
  const r = await S.search(fake, dbs, 'merek', new Map());
  t(r.hits.length === 3 && r.failed === 1 && r.hits[0].db.reviewer === 'Reviewer A', 'cari');
  const c = await S.fetchCurve(fake, dbs[0], 'Merek Satu');
  t(c.channels === 'L+R' && c.points.length >= 24 && Math.abs(c.points[10].db - 81) < 0.01, 'rata-rata L+R');
  t((await S.fetchCurve(fake, dbs[0], 'Dua A')).channels === 'L', 'satu kanal');
  let threw = false; try { await S.fetchCurve(fake, dbs[0], 'Dua B'); } catch (e) { threw = true; }
  t(threw, 'bukan data ditolak');
  console.log('test_squig: ' + ok + ' lolos, ' + bad + ' gagal'); process.exit(bad ? 1 : 0);
})();
