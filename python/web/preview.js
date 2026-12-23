/* =====================================================
   preview.js
   Port animasi dari jam_animasi_musik.ino ke JavaScript + <canvas>,
   dipakai cuma untuk PRATINJAU di website. Logikanya sengaja dibuat
   semirip mungkin dengan kode Arduino aslinya (nama fungsi & variabel
   bahkan sengaja disamakan) supaya gampang dibandingkan/dirawat.

   Data suara di sini PALSU (disimulasikan), bukan dari musik asli -
   cuma untuk menunjukkan "begini kira-kira gerakannya".
===================================================== */

const SINUS = [4,5,6,7,7,7,6,5,3,2,1,0,0,0,1,2];
const HATI_BESAR = [0,102,255,255,126,60,24,0];
const HATI_KECIL = [0,0,36,126,60,24,0,0];
const ANGKA = [
  [30,51,51,51,51,51,51,30], [12,28,12,12,12,12,12,63],
  [30,51,3,6,12,24,48,63],   [30,51,3,14,3,3,51,30],
  [6,14,30,54,63,6,6,6],     [63,48,48,62,3,3,51,30],
  [30,51,48,62,51,51,51,30], [63,3,3,6,12,12,12,12],
  [30,51,51,30,51,51,51,30], [30,51,51,31,3,3,51,30],
];

const bagi = (a, b) => Math.trunc(a / b);
const jepit = (v, lo, hi) => Math.max(lo, Math.min(hi, v));

/* ---------- "layar" 32x8, sama konsepnya dengan layar[8] di .ino ---------- */
class Layar {
  constructor() { this.baris = new Array(8).fill(0); }
  bersih() { this.baris.fill(0); }
  titik(x, y) { if (x >= 0 && x < 32 && y >= 0 && y < 8) this.baris[y] |= (1 << x); }
  hapusTitik(x, y) { if (x >= 0 && x < 32 && y >= 0 && y < 8) this.baris[y] &= ~(1 << x); }
  kotak(x, y, w, h) { for (let i = 0; i < w; i++) for (let j = 0; j < h; j++) this.titik(x + i, y + j); }
  bingkai(x, y, w, h) {
    this.kotak(x, y, w, 1);
    this.kotak(x, y + h - 1, w, 1);
    this.kotak(x, y, 1, h);
    this.kotak(x + w - 1, y, 1, h);
  }
}

function riak(s, i) { return bagi(SINUS[(i * 2 + bagi(s.fase, 2)) & 15] - 4, 3); }

function lempar(s, i) {
  s.pX[i] = 15 + Math.floor(Math.random() * 2);
  s.pY[i] = 3 + Math.floor(Math.random() * 2);
  s.vX[i] = Math.floor(Math.random() * 7) - 3;
  s.vY[i] = Math.floor(Math.random() * 3) - 1;
  if (s.vX[i] === 0) s.vX[i] = 1;
}

/* ---------- status simulasi per kartu pratinjau ---------- */
function statusBaru() {
  const s = {
    suara: new Array(16).fill(0),
    halus: new Array(16).fill(0),
    puncak: new Array(16).fill(0),
    fase: 0, dentum: 0, hitungDentum: 0, bassRata: 0, dentumTerakhir: 0,
    pX: new Array(20).fill(0), pY: new Array(20).fill(0),
    vX: new Array(20).fill(0), vY: new Array(20).fill(0),
    tetes: new Array(32).fill(0),
  };
  for (let i = 0; i < 20; i++) lempar(s, i);
  for (let x = 0; x < 32; x++) s.tetes[x] = -Math.floor(Math.random() * 12);
  return s;
}

/* ---------- simulasi suara palsu + deteksi beat (meniru olahSuara & deteksiDentum) ---------- */
function langkahSuaraPalsu(s, t, gayaUntukKembangApi) {
  for (let i = 0; i < 16; i++) {
    const dasar = 3.6 + 3.1 * Math.sin(t * (0.65 + i * 0.045) + i * 0.9);
    const acak = (Math.random() - 0.5) * 1.6;
    s.suara[i] = jepit(Math.round(dasar + acak), 0, 8);
  }
  for (let i = 0; i < 16; i++) {
    if (s.suara[i] >= s.halus[i]) s.halus[i] = s.suara[i];
    else s.halus[i] = Math.max(0, s.halus[i] - 1);
    if (s.halus[i] >= s.puncak[i]) s.puncak[i] = s.halus[i];
    else if (s.fase % 4 === 0) s.puncak[i] = Math.max(0, s.puncak[i] - 1);
  }
  const bass = bagi(s.suara[0] + s.suara[1] + s.suara[2], 3);
  const sekarang = performance.now();
  if (bass >= 4 && bass * 8 > s.bassRata + 4 && sekarang - s.dentumTerakhir > 220) {
    s.dentumTerakhir = sekarang;
    s.dentum = 6;
    s.hitungDentum++;
    if (gayaUntukKembangApi) for (let i = 0; i < 20; i++) lempar(s, i);
  }
  s.bassRata = bagi(s.bassRata * 7 + bass * 8, 8);
}

/* ---------- animasi (diport dari bagian 10 & 11 jam_animasi_musik.ino) ---------- */
function animEqualizer(L, s, gaya) {
  const naik = s.dentum > 3 ? 2 : 0;
  for (let i = 0; i < 16; i++) {
    const t = jepit(s.halus[i] + naik + riak(s, i), 1, 8);
    if (gaya === 0) L.kotak(i * 2, 8 - t, 2, t);
    if (gaya === 1) L.kotak(i * 2, 0, 2, t);
    if (gaya === 2) { L.kotak(i * 2, 8 - t, 1, t); if (s.puncak[i]) L.titik(i * 2, 8 - s.puncak[i]); }
    if (gaya === 3) L.kotak(i * 2, 8 - Math.max(1, t), 2, s.dentum > 3 ? 2 : 1);
  }
}
function animCermin(L, s) {
  const naik = s.dentum > 3 ? 2 : 0;
  for (let i = 0; i < 16; i++) {
    const t = jepit(bagi(s.halus[i] + 1, 2) + bagi(naik, 2) + riak(s, i), 1, 4);
    L.kotak(16 + i, 4 - t, 1, t * 2);
    L.kotak(15 - i, 4 - t, 1, t * 2);
  }
}
function animTabrakan(L, s) {
  const naik = s.dentum > 3 ? 2 : 0;
  for (let y = 0; y < 8; y++) {
    const kiri = s.halus[y * 2] * 2 + naik * 2 + riak(s, y) * 2 + 2;
    const kanan = s.halus[y * 2 + 1] * 2 + naik * 2 - riak(s, y) * 2 + 2;
    L.kotak(0, y, kiri, 1);
    L.kotak(32 - kanan, y, kanan, 1);
  }
}
function animOmbak(L, s) {
  const bass = bagi(s.suara[0] + s.suara[1] + s.suara[2], 3);
  const t = jepit(bagi(bass, 2) + s.dentum, 2, 8);
  for (let x = 0; x < 32; x++) {
    L.titik(x, 4 + bagi((SINUS[(x + bagi(s.fase, 2)) & 15] - 4) * t, 8));
    L.titik(x, 4 + bagi((SINUS[(x + 7 + bagi(s.fase, 3)) & 15] - 4) * t, 8));
  }
}
function animCincin(L, s) {
  for (let y = 0; y < 8; y++) for (let x = 0; x < 32; x++) {
    const d = bagi(Math.abs(x * 2 - 31), 2) + bagi(Math.abs(y * 2 - 7), 2);
    if ((d + 60 - bagi(s.fase, 2) % 6) % 6 === 0) L.titik(x, y);
  }
  if (s.dentum > 3) L.kotak(13, 2, 6, 4);
}
function animSpeaker(L, s) {
  const k = (s.dentum > 2 || bagi(s.fase, 6) % 2) ? 0 : 1;
  for (let sisi = 0; sisi < 2; sisi++) {
    const x = sisi ? 24 : 0;
    L.bingkai(x + k, k, 8 - 2 * k, 8 - 2 * k);
    L.kotak(x + 3, 3, 2, 2);
  }
  for (let i = 0; i < 7; i++) {
    const t = jepit(s.halus[i * 2] + riak(s, i) * 2, 1, 8);
    L.kotak(9 + i * 2, 8 - t, 1, t);
  }
}
function animRobot(L, s) {
  const turun = s.dentum > 3 ? 2 : 0;
  const geser = bagi(SINUS[bagi(s.fase, 3) & 15] - 4, 2);
  const lirik = bagi(s.fase, 12) % 3 - 1;
  for (let sisi = 0; sisi < 2; sisi++) {
    const x = (sisi ? 20 : 4) + geser;
    L.kotak(x + 1, turun, 6, 8 - turun * 2);
    L.kotak(x, turun + 1, 8, 6 - turun * 2);
    for (let i = 3; i < 5; i++) { L.hapusTitik(x + i + lirik, 3); L.hapusTitik(x + i + lirik, 4); }
  }
  const mulut = Math.max(1, bagi(s.suara[4], 2) + riak(s, 3));
  L.kotak(14 + geser, 8 - mulut, 4, mulut);
}
function animKembangApi(L, s) {
  for (let i = 0; i < 20; i++) {
    L.titik(s.pX[i], s.pY[i]);
    L.titik(s.pX[i] - bagi(s.vX[i], 2), s.pY[i]);
    s.pX[i] += s.vX[i];
    if (s.fase % 2 === 0) s.pY[i] += s.vY[i];
    if (s.pX[i] < 0 || s.pX[i] > 31 || s.pY[i] < 0 || s.pY[i] > 7) lempar(s, i);
  }
}
function animHujan(L, s) {
  for (let x = 0; x < 32; x++) {
    L.titik(x, s.tetes[x]);
    L.titik(x, s.tetes[x] - 1);
    if (s.dentum > 3) L.titik(x, s.tetes[x] - 2);
    if (s.dentum > 0 || s.fase % 2 === 0) s.tetes[x]++;
    if (s.tetes[x] > 9) s.tetes[x] = -Math.floor(Math.random() * 11) - 1;
  }
}
function animTerowongan(L, s) {
  for (let k = 0; k < 4; k++)
    if ((k + 4 - bagi(s.fase, 3) % 4) % 4 <= (s.dentum > 2 ? 1 : 0))
      L.bingkai(12 - k * 4, 3 - k, 8 + k * 8, 2 + k * 2);
}
function animDNA(L, s) {
  for (let x = 0; x < 32; x++) {
    const p = x + bagi(s.fase, 2);
    const a = SINUS[p & 15], c = SINUS[(p + 8) & 15];
    L.titik(x, a); L.titik(x, c);
    if (s.dentum > 3 || p % 3 === 0)
      for (let y = Math.min(a, c); y < Math.max(a, c); y += 2) L.titik(x, y);
  }
}
function animGaris(L, s) {
  let sebelum = 7 - jepit(s.halus[0] - 1, 0, 7);
  for (let x = 0; x < 32; x++) {
    const y = 7 - jepit(s.halus[bagi(x, 2)] - 1 + riak(s, x), 0, 7);
    for (let i = Math.min(y, sebelum); i <= Math.max(y, sebelum); i++) {
      L.titik(x, i);
      if (s.dentum > 3) L.titik(x, i + 1);
    }
    sebelum = y;
  }
}
function animBintang(L, s) {
  for (let i = 0; i < 20; i++) {
    L.titik(s.pX[i], s.pY[i]);
    if (s.dentum > 2) L.titik(s.pX[i] - bagi(s.vX[i], 2), s.pY[i]);
    s.pX[i] += s.dentum > 2 ? s.vX[i] * 2 : s.vX[i];
    if (s.pX[i] < 0 || s.pX[i] > 31) { lempar(s, i); s.pY[i] = Math.floor(Math.random() * 8); }
  }
}
function animCatur(L, s) {
  const bass = bagi(s.suara[0] + s.suara[1] + s.suara[2], 3);
  const t = jepit(bagi(bass, 2) + bagi(s.dentum, 3), 1, 4);
  for (let y = 4 - t; y < 4 + t; y++) for (let x = 0; x < 32; x++)
    if ((bagi(bagi(x + bagi(s.fase, 2), 4) + bagi(y, 4) + s.hitungDentum, 1)) % 2 !== 0) L.titik(x, y);
}
function animHati(L, s) {
  const h = s.dentum > 2 ? HATI_BESAR : HATI_KECIL;
  for (let n = 0; n < 3; n++) for (let y = 0; y < 8; y++) {
    const baris = h[y];
    for (let k = 0; k < 8; k++)
      if (baris & (128 >> k)) L.titik(1 + n * 11 + k, y + riak(s, n * 3));
  }
}
function animLaser(L, s) {
  const tebal = s.dentum > 3 ? 3 : 1;
  for (let y = 0; y < 8; y++) for (let x = 0; x < 32; x++) {
    const p = (s.hitungDentum % 2) ? x + y : x - y + 8;
    if ((p + s.fase) % 8 < tebal) L.titik(x, y);
  }
}
function animBlok(L, s) {
  const bass = bagi(s.suara[0] + s.suara[1] + s.suara[2], 3);
  for (let i = 0; i < 16; i++) {
    const x = (i % 8) * 4, y = bagi(i, 8) * 4;
    const acak = i * 7 + s.hitungDentum * 5 + bagi(s.fase, 5);
    if (acak % 9 < Math.max(2, bagi(bass + 1, 2))) L.kotak(x, y, 3, s.dentum > 3 ? 4 : 3);
    else L.titik(x + 1, y + 1);
  }
}
function gambarPacman(L, s, p) {
  L.kotak(p + 1, 0, 5, 8);
  L.kotak(p, 1, 7, 6);
  L.hapusTitik(p + 3, 1);
  if (bagi(s.fase, 3) % 2)
    for (let k = 0; k < 4; k++)
      for (let y = 3 - bagi(k, 2); y <= 4 + bagi(k, 2); y++) L.hapusTitik(p + 3 + k, y);
}
function animPacman(L, s) {
  const p = (bagi(s.fase, 2) % 48) - 8;
  for (let x = 0; x < 32; x++)
    if (x > p + 7 && x % 4 === 0) L.kotak(x, 3, 1, s.dentum > 3 ? 3 : 2);
  gambarPacman(L, s, p);
}
function animRadar(L, s) {
  const p = s.fase % 40;
  for (let y = 0; y < 8; y++) {
    L.titik(p - bagi(y, 2), y);
    L.titik(39 - p - bagi(y, 2), 7 - y);
  }
  for (let i = 0; i < 16; i++)
    if (s.halus[i] > 3) L.kotak(i * 2, (i * 5 + s.hitungDentum) % 7, 2, s.dentum > 3 ? 2 : 1);
}
function animUlar(L, s) {
  for (let i = 0; i < 24; i++) {
    const x = (bagi(s.fase, 2) + i) % 40 - 4;
    const y = SINUS[(x + bagi(s.fase, 4)) & 15];
    L.titik(x, y);
    if (s.dentum > 3 || i > 20) L.titik(x, y - 1);
  }
}
function animBola(L, s) {
  for (let i = 0; i < 5; i++) {
    let x = (bagi(s.fase, i % 2 + 1) + i * 13) % 60;
    if (x > 30) x = 60 - x;
    let y = (bagi(s.fase, 2) + i * 3) % 12;
    if (y > 6) y = 12 - y;
    L.kotak(x, y, 2, 2);
    if (s.dentum > 3) L.bingkai(x - 1, y - 1, 4, 4);
  }
}
function animMeteor(L, s) {
  for (let i = 0; i < 7; i++) {
    const y = (bagi(s.fase, 2) + i * 5) % 14 - 3;
    const x = (i * 9 + 40 - y) % 34;
    const ekor = s.dentum > 3 ? 5 : 3;
    for (let e = 0; e < ekor; e++) L.titik(x + e, y - e);
  }
}
function gambarJam(L) {
  const d = new Date();
  const jam = d.getHours(), menit = d.getMinutes();
  const angka = (x, n) => { for (let y = 0; y < 8; y++) { const b = ANGKA[n][y]; for (let k = 0; k < 6; k++) if (b & (32 >> k)) L.titik(x + k, y); } };
  angka(1, bagi(jam, 10)); angka(8, jam % 10);
  if (d.getSeconds() % 2 === 0) for (let x = 15; x <= 16; x++) { L.titik(x,1); L.titik(x,2); L.titik(x,5); L.titik(x,6); }
  angka(18, bagi(menit, 10)); angka(25, menit % 10);
}

/* index 0-24, urutannya SAMA PERSIS dengan switch(gaya) di jam_animasi_musik.ino */
const DAFTAR_GAYA = [
  (L, s) => animEqualizer(L, s, 0), (L, s) => animEqualizer(L, s, 1),
  (L, s) => animEqualizer(L, s, 2), (L, s) => animEqualizer(L, s, 3),
  animCermin, animTabrakan, animOmbak, animCincin, animSpeaker, animRobot,
  animKembangApi, animHujan, animTerowongan, animDNA, animGaris, animBintang,
  animCatur, animHati, animLaser, animBlok, animPacman, animRadar, animUlar,
  animBola, animMeteor,
];
const PAKAI_KEMBANG_API = new Set([10]); // untuk ledakan serentak tiap beat

/* ---------- render ke canvas, gaya LED dot-matrix ---------- */
function gambarKeCanvas(ctx, L, lebarPx, tinggiPx, warna) {
  const pitch = lebarPx / 32;
  ctx.fillStyle = "#04060a";
  ctx.fillRect(0, 0, lebarPx, tinggiPx);
  for (let y = 0; y < 8; y++) {
    for (let x = 0; x < 32; x++) {
      const nyala = (L.baris[y] >>> x) & 1;
      const cx = x * pitch + pitch / 2;
      const cy = y * pitch + pitch / 2;
      const r = pitch * 0.36;
      ctx.beginPath();
      ctx.arc(cx, cy, r, 0, Math.PI * 2);
      if (nyala) {
        ctx.fillStyle = warna;
        ctx.shadowColor = warna;
        ctx.shadowBlur = pitch * 0.9;
      } else {
        ctx.fillStyle = "rgba(255,255,255,0.055)";
        ctx.shadowBlur = 0;
      }
      ctx.fill();
    }
  }
  ctx.shadowBlur = 0;
}

/* ---------- mesin pratinjau: satu rAF loop untuk semua kartu ---------- */
const JEDA_LANGKAH_MS = 33;
const daftarKartu = [];
let dijeda = false;

function daftarkanPratinjau(canvas, jenis, idx) {
  const ctx = canvas.getContext("2d");
  const kartu = {
    canvas, ctx, idx, jenis,
    status: statusBaru(),
    terlihat: false,
    waktuLangkahBerikut: 0,
    warna: jenis === "bicara" ? "#38d39f" : "#ffb347",
  };
  daftarKartu.push(kartu);
  const io = new IntersectionObserver((entries) => {
    entries.forEach((e) => { kartu.terlihat = e.isIntersecting; });
  }, { threshold: 0.05 });
  io.observe(canvas);
  return kartu;
}

function langkahKartu(kartu, sekarang) {
  const s = kartu.status;
  s.fase += s.dentum > 2 ? 3 : 1;
  langkahSuaraPalsu(s, sekarang / 1000, kartu.jenis === "gaya" && PAKAI_KEMBANG_API.has(kartu.idx));
  if (s.dentum > 0) s.dentum--;
}

function gambarKartu(kartu) {
  const L = new Layar();
  if (kartu.jenis === "gaya") DAFTAR_GAYA[kartu.idx](L, kartu.status);
  else if (kartu.jenis === "bicara") animRobot(L, kartu.status);
  else if (kartu.jenis === "jam") gambarJam(L);
  gambarKeCanvas(kartu.ctx, L, kartu.canvas.width, kartu.canvas.height, kartu.warna);
}

function loopUtama(waktu) {
  if (!dijeda) {
    for (const kartu of daftarKartu) {
      if (!kartu.terlihat) continue;
      if (waktu >= kartu.waktuLangkahBerikut) {
        kartu.waktuLangkahBerikut = waktu + JEDA_LANGKAH_MS;
        langkahKartu(kartu, waktu);
        gambarKartu(kartu);
      }
    }
  }
  requestAnimationFrame(loopUtama);
}
requestAnimationFrame(loopUtama);

window.Pratinjau = {
  daftarkan: daftarkanPratinjau,
  setJeda(v) { dijeda = v; },
  jedaAktif() { return dijeda; },
};
