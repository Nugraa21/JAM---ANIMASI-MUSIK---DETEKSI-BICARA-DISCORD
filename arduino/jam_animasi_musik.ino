// =====================================================
//  JAM + ANIMASI MUSIK + DETEKSI BICARA DISCORD
//  (dipakai bersama py.py + website pengaturan)
//
//  Hening         : jam besar
//  Ada musik       : 25 animasi acak yang mengikuti beat (bisa diatur dari website)
//  Ada yg ngomong  : animasi robot bicara, mulut & anggukan ikut suara Discord
//
//  Protokol serial (dari py.py), 115200 baud:
//   - Marker 255 = FRAME DATA   : mode(1) + suara[16] + jam + menit + detik  (20 byte)
//   - Marker 254 = FRAME SETTING: bitmaskGaya(4) + lamaGaya(2) + lamaTransisi(1)
//                                 + jedaHening(2) + ancangAncang(2)
//                                 + terangDasar(1) + terangDentum(1)         (13 byte)
// =====================================================

// ---------- 1. LIBRARY ----------
#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <SPI.h>

// ---------- 2. PIN DAN HARDWARE ----------
#define HARDWARE_TYPE MD_MAX72XX::FC16_HW
#define MAX_DEVICES 4
#define CS_PIN 3
#define DATA_PIN 2
#define CLK_PIN 4

// ---------- 3. PENGATURAN (nilai awal, semuanya bisa diubah lewat website) ----------
unsigned long LAMA_GAYA    = 5000;  // ganti animasi (milidetik)
unsigned int  JEDA_HENING  = 300;   // hening sebelum balik ke jam (ms)
unsigned int  ANCANG_ANCANG = 250;  // ms sebelum ganti, layar berkedip sbg isyarat
byte TERANG_DASAR   = 1;            // kecerahan normal (0-15)
byte TERANG_DENTUM  = 5;            // kecerahan saat bass menghentak / lagi ngomong keras
byte LAMA_TRANSISI  = 32;           // frame transisi (32 = sekitar 1 detik)
const byte JUMLAH_GAYA = 25;        // banyaknya jenis animasi musik (tetap, firmware)

bool gayaAktif[JUMLAH_GAYA];         // true = animasi ini boleh muncul (diatur dari website)
byte jumlahAktifSaatIni = JUMLAH_GAYA;

// ---------- 4. VARIABEL ----------
// Layar
MD_Parola myDisplay = MD_Parola(HARDWARE_TYPE, DATA_PIN, CLK_PIN, CS_PIN, MAX_DEVICES);
MD_MAX72XX *mx;
uint32_t layar[8];                       // gambar sementara, 8 baris x 32 kolom

// Transisi antar animasi
uint32_t layarLama[8];                   // gambar animasi sebelumnya
byte transisi = 0;                       // sisa frame transisi
byte jenisTransisi = 0;

// Data dari laptop (frame DATA)
byte paket[20];                          // mode + 16 suara + jam, menit, detik
byte paketSet[13];                       // isi frame SETTING
byte modeFrame = 0;                      // 0 = bukan sedang baca frame, 1 = data, 2 = setting
byte posisi = 0;                         // posisi baca payload saat ini
byte suara[16];                          // tinggi suara tiap frekuensi (0-8)
byte halus[16];                          // suara yang turunnya diperhalus
byte puncak[16];                         // titik puncak equalizer

byte modeAudio = 0;                      // 0 = musik biasa, 1 = ada yang ngomong (Discord)
byte modeAudioLama = 0;

// Waktu
long waktu;                              // detik sejak jam 00:00
unsigned long detikTerakhir, dataTerakhir, frameTerakhir;
unsigned long bunyiTerakhir, dentumTerakhir, gantiTerakhir;
bool adaMusik = false;

// Beat
byte dentum = 0;                         // 6 saat bass menghentak, lalu turun
byte hitungDentum = 0;                   // jumlah dentuman
int bassRata = 0;                        // rata-rata bass x8
uint16_t fase = 0;                       // penggerak animasi, lebih cepat saat beat

// Animasi
byte urutan[JUMLAH_GAYA];                // urutan acak
byte giliran = JUMLAH_GAYA;
byte gaya = 0;                           // animasi yang sedang tampil
int8_t pX[20], pY[20], vX[20], vY[20];   // partikel: posisi dan arah
int8_t tetes[32];                        // posisi tetes hujan

// ---------- 5. GAMBAR BAWAAN ----------
// Angka jam 6x8
const byte angka[10][8] PROGMEM = {
  {30,51,51,51,51,51,51,30}, {12,28,12,12,12,12,12,63},
  {30,51,3,6,12,24,48,63},   {30,51,3,14,3,3,51,30},
  {6,14,30,54,63,6,6,6},     {63,48,48,62,3,3,51,30},
  {30,51,48,62,51,51,51,30}, {63,3,3,6,12,12,12,12},
  {30,51,51,30,51,51,51,30}, {30,51,51,31,3,3,51,30}
};
const byte hatiBesar[8] PROGMEM = {0,102,255,255,126,60,24,0};
const byte hatiKecil[8] PROGMEM = {0,0,36,126,60,24,0,0};
const byte sinus[16] = {4,5,6,7,7,7,6,5,3,2,1,0,0,0,1,2};

// Tabel pelicin (ease-in-out) supaya transisi tidak terasa patah di awal/akhir
const byte pelicin[16] PROGMEM = {0,1,2,3,5,6,8,9,10,11,12,13,14,14,15,15};
byte halusin(byte t) { return pgm_read_byte(&pelicin[t & 15]); }

// ---------- 6. FUNGSI DASAR GAMBAR ----------
void titik(int x, int y) {
  if (x >= 0 && x < 32 && y >= 0 && y < 8) layar[y] |= 1UL << x;
}
void hapusTitik(int x, int y) {
  if (x >= 0 && x < 32 && y >= 0 && y < 8) layar[y] &= ~(1UL << x);
}
void kotak(int x, int y, int w, int h) {
  for (int i = 0; i < w; i++)
    for (int j = 0; j < h; j++) titik(x + i, y + j);
}
void bingkai(int x, int y, int w, int h) {
  kotak(x, y, w, 1);
  kotak(x, y + h - 1, w, 1);
  kotak(x, y, 1, h);
  kotak(x + w - 1, y, 1, h);
}
void tampil() {
  mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 32; x++)
      mx->setPoint(7 - y, x, (layar[y] >> x) & 1);
  mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
}
int riak(int i) {
  return (sinus[(i * 2 + fase / 2) & 15] - 4) / 3;
}

// ---------- 7. FUNGSI JAM ----------
void gambarAngka(byte x, byte n) {
  for (int y = 0; y < 8; y++) {
    byte baris = pgm_read_byte(&angka[n][y]);
    for (int k = 0; k < 6; k++)
      if (baris & (32 >> k)) titik(x + k, y);
  }
}
void modeJam() {
  int jam = waktu / 3600, menit = (waktu / 60) % 60;
  gambarAngka(1, jam / 10);
  gambarAngka(8, jam % 10);
  if (waktu % 2 == 0)
    for (int x = 15; x <= 16; x++) {
      titik(x, 1); titik(x, 2); titik(x, 5); titik(x, 6);
    }
  gambarAngka(18, menit / 10);
  gambarAngka(25, menit % 10);
}
void hitungWaktu() {
  while (millis() - detikTerakhir >= 1000) {
    detikTerakhir += 1000;
    waktu = (waktu + 1) % 86400L;
  }
}

// ---------- 8. BACA SERIAL (frame DATA & SETTING) ----------
void terapkanPengaturan() {
  uint32_t bm = ((uint32_t)paketSet[0]) | ((uint32_t)paketSet[1] << 8)
              | ((uint32_t)paketSet[2] << 16) | ((uint32_t)paketSet[3] << 24);
  for (byte i = 0; i < JUMLAH_GAYA; i++) gayaAktif[i] = (bm >> i) & 1UL;

  LAMA_GAYA     = ((unsigned long)paketSet[4] << 8) | paketSet[5];
  LAMA_TRANSISI = paketSet[6];
  JEDA_HENING   = ((unsigned int)paketSet[7] << 8) | paketSet[8];
  ANCANG_ANCANG = ((unsigned int)paketSet[9] << 8) | paketSet[10];
  TERANG_DASAR  = paketSet[11];
  TERANG_DENTUM = paketSet[12];

  giliran = JUMLAH_GAYA;   // paksa kocok ulang urutan sesuai animasi aktif yang baru
}

void bacaSerial() {
  while (Serial.available()) {
    byte b = Serial.read();
    if (b == 255) { modeFrame = 1; posisi = 0; continue; }
    if (b == 254) { modeFrame = 2; posisi = 0; continue; }

    if (modeFrame == 1 && posisi < 20) {
      paket[posisi++] = b;
      if (posisi == 20) {
        modeAudio = paket[0];
        for (int i = 0; i < 16; i++) suara[i] = min(paket[1 + i], (byte)8);
        byte jm = paket[17], mn = paket[18], dt = paket[19];
        if (jm < 24 && mn < 60 && dt < 60) {
          long laptop = (long)jm * 3600L + mn * 60L + dt;
          if (laptop != waktu) { waktu = laptop; detikTerakhir = millis(); }
        }
        dataTerakhir = millis();
        modeFrame = 0;
      }
    } else if (modeFrame == 2 && posisi < 13) {
      paketSet[posisi++] = b;
      if (posisi == 13) {
        terapkanPengaturan();
        modeFrame = 0;
      }
    }
  }
}

// ---------- 9. SUARA DAN BEAT ----------
void olahSuara() {
  if (millis() - dataTerakhir > 500) memset(suara, 0, sizeof(suara));

  bool berbunyi = false;
  for (int i = 0; i < 16; i++) {
    if (suara[i] >= halus[i]) halus[i] = suara[i];
    else halus[i]--;
    if (halus[i] >= puncak[i]) puncak[i] = halus[i];
    else if (fase % 4 == 0) puncak[i]--;
    if (suara[i] > 1) berbunyi = true;
  }

  if (berbunyi) {
    bunyiTerakhir = millis();
    adaMusik = true;
  } else if (millis() - bunyiTerakhir > JEDA_HENING) {
    adaMusik = false;
  }
}

void deteksiDentum() {
  int bass = (suara[0] + suara[1] + suara[2]) / 3;
  if (bass >= 4 && bass * 8 > bassRata + 4 && millis() - dentumTerakhir > 220) {
    dentumTerakhir = millis();
    dentum = 6;
    hitungDentum++;
    if (gaya == 10)
      for (byte i = 0; i < 20; i++) lempar(i);
  }
  bassRata = (bassRata * 7 + bass * 8) / 8;
}

// ---------- 10. PENGATUR ANIMASI ----------
void lempar(byte i) {
  pX[i] = 15 + random(2);
  pY[i] = 3 + random(2);
  vX[i] = random(-3, 4);
  vY[i] = random(-1, 2);
  if (vX[i] == 0) vX[i] = 1;
}

byte pilihTransisi(byte g) {
  if (g <= 5 || g == 14) return 0;
  if (g == 7 || g == 8 || g == 12 || g == 17) return 1;
  if (g == 6 || g == 13 || g == 20 || g == 22) return 2;
  if (g == 9 || g == 16 || g == 18) return 4;
  return 3;
}

// Memilih animasi berikutnya secara acak, hanya dari yang AKTIF, tanpa langsung mengulang
void gantiGaya() {
  transisi = LAMA_TRANSISI;
  if (giliran >= jumlahAktifSaatIni) {
    byte n = 0;
    for (byte i = 0; i < JUMLAH_GAYA; i++) if (gayaAktif[i]) urutan[n++] = i;
    if (n == 0) { urutan[0] = 0; n = 1; }   // jaga-jaga kalau semua dimatikan dari website
    for (byte i = n - 1; i > 0; i--) {
      byte j = random(i + 1), t = urutan[i];
      urutan[i] = urutan[j];
      urutan[j] = t;
    }
    giliran = 0;
    jumlahAktifSaatIni = n;
  }
  gaya = urutan[giliran++];
  jenisTransisi = pilihTransisi(gaya);
  gantiTerakhir = millis();
  for (byte i = 0; i < 20; i++) lempar(i);
}

// ---------- 11. ANIMASI ----------
void animEqualizer(int naik) {
  for (int i = 0; i < 16; i++) {
    int t = constrain(halus[i] + naik + riak(i), 1, 8);
    if (gaya == 0) kotak(i * 2, 8 - t, 2, t);
    if (gaya == 1) kotak(i * 2, 0, 2, t);
    if (gaya == 2) {
      kotak(i * 2, 8 - t, 1, t);
      if (puncak[i]) titik(i * 2, 8 - puncak[i]);
    }
    if (gaya == 3) kotak(i * 2, 8 - max(1, t), 2, dentum > 3 ? 2 : 1);
  }
}
void animCermin(int naik) {
  for (int i = 0; i < 16; i++) {
    int t = constrain((halus[i] + 1) / 2 + naik / 2 + riak(i), 1, 4);
    kotak(16 + i, 4 - t, 1, t * 2);
    kotak(15 - i, 4 - t, 1, t * 2);
  }
}
void animTabrakan(int naik) {
  for (int y = 0; y < 8; y++) {
    int kiri = halus[y * 2] * 2 + naik * 2 + riak(y) * 2 + 2;
    int kanan = halus[y * 2 + 1] * 2 + naik * 2 - riak(y) * 2 + 2;
    kotak(0, y, kiri, 1);
    kotak(32 - kanan, y, kanan, 1);
  }
}
void animOmbak(int bass) {
  int t = constrain(bass / 2 + dentum, 2, 8);
  for (int x = 0; x < 32; x++) {
    titik(x, 4 + (sinus[(x + fase / 2) & 15] - 4) * t / 8);
    titik(x, 4 + (sinus[(x + 7 + fase / 3) & 15] - 4) * t / 8);
  }
}
void animCincin() {
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 32; x++) {
      int d = abs(x * 2 - 31) / 2 + abs(y * 2 - 7) / 2;
      if ((d + 60 - (fase / 2) % 6) % 6 == 0) titik(x, y);
    }
  if (dentum > 3) kotak(13, 2, 6, 4);
}
void animSpeaker() {
  int k = (dentum > 2 || (fase / 6) % 2) ? 0 : 1;
  for (int sisi = 0; sisi < 2; sisi++) {
    int x = sisi ? 24 : 0;
    bingkai(x + k, k, 8 - 2 * k, 8 - 2 * k);
    kotak(x + 3, 3, 2, 2);
  }
  for (int i = 0; i < 7; i++) {
    int t = constrain(halus[i * 2] + riak(i) * 2, 1, 8);
    kotak(9 + i * 2, 8 - t, 1, t);
  }
}
// Robot: dipakai untuk animasi musik gaya 9, JUGA dipakai untuk mode "lagi ngomong"
void animRobot() {
  int turun = dentum > 3 ? 2 : 0;
  int geser = (sinus[(fase / 3) & 15] - 4) / 2;
  int lirik = (fase / 12) % 3 - 1;
  for (int sisi = 0; sisi < 2; sisi++) {
    int x = (sisi ? 20 : 4) + geser;
    kotak(x + 1, turun, 6, 8 - turun * 2);
    kotak(x, turun + 1, 8, 6 - turun * 2);
    for (int i = 3; i < 5; i++) { hapusTitik(x + i + lirik, 3); hapusTitik(x + i + lirik, 4); }
  }
  int mulut = max(1, suara[4] / 2 + riak(3));
  kotak(14 + geser, 8 - mulut, 4, mulut);
}
void animKembangApi() {
  for (byte i = 0; i < 20; i++) {
    titik(pX[i], pY[i]);
    titik(pX[i] - vX[i] / 2, pY[i]);
    pX[i] += vX[i];
    if (fase % 2 == 0) pY[i] += vY[i];
    if (pX[i] < 0 || pX[i] > 31 || pY[i] < 0 || pY[i] > 7) lempar(i);
  }
}
void animHujan() {
  for (int x = 0; x < 32; x++) {
    titik(x, tetes[x]);
    titik(x, tetes[x] - 1);
    if (dentum > 3) titik(x, tetes[x] - 2);
    if (dentum > 0 || fase % 2 == 0) tetes[x]++;
    if (tetes[x] > 9) tetes[x] = -random(1, 12);
  }
}
void animTerowongan() {
  for (int k = 0; k < 4; k++)
    if ((k + 4 - (fase / 3) % 4) % 4 <= (dentum > 2 ? 1 : 0))
      bingkai(12 - k * 4, 3 - k, 8 + k * 8, 2 + k * 2);
}
void animDNA() {
  for (int x = 0; x < 32; x++) {
    uint16_t p = x + fase / 2;
    int a = sinus[p & 15], c = sinus[(p + 8) & 15];
    titik(x, a);
    titik(x, c);
    if (dentum > 3 || p % 3 == 0)
      for (int y = min(a, c); y < max(a, c); y += 2) titik(x, y);
  }
}
void animGaris() {
  int sebelum = 7 - constrain(halus[0] - 1, 0, 7);
  for (int x = 0; x < 32; x++) {
    int y = 7 - constrain(halus[x / 2] - 1 + riak(x), 0, 7);
    for (int i = min(y, sebelum); i <= max(y, sebelum); i++) {
      titik(x, i);
      if (dentum > 3) titik(x, i + 1);
    }
    sebelum = y;
  }
}
void animBintang() {
  for (byte i = 0; i < 20; i++) {
    titik(pX[i], pY[i]);
    if (dentum > 2) titik(pX[i] - vX[i] / 2, pY[i]);
    pX[i] += dentum > 2 ? vX[i] * 2 : vX[i];
    if (pX[i] < 0 || pX[i] > 31) { lempar(i); pY[i] = random(8); }
  }
}
void animCatur(int bass) {
  int t = constrain(bass / 2 + dentum / 3, 1, 4);
  for (int y = 4 - t; y < 4 + t; y++)
    for (int x = 0; x < 32; x++)
      if ((((x + fase / 2) / 4) + y / 4 + hitungDentum) & 1) titik(x, y);
}
void animHati() {
  const byte *h = dentum > 2 ? hatiBesar : hatiKecil;
  for (int n = 0; n < 3; n++)
    for (int y = 0; y < 8; y++) {
      byte baris = pgm_read_byte(h + y);
      for (int k = 0; k < 8; k++)
        if (baris & (128 >> k)) titik(1 + n * 11 + k, y + riak(n * 3));
    }
}
void animLaser() {
  int tebal = dentum > 3 ? 3 : 1;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 32; x++) {
      int p = (hitungDentum % 2) ? x + y : x - y + 8;
      if ((p + fase) % 8 < tebal) titik(x, y);
    }
}
void animBlok(int bass) {
  for (int i = 0; i < 16; i++) {
    int x = (i % 8) * 4, y = (i / 8) * 4;
    int acak = i * 7 + hitungDentum * 5 + fase / 5;
    if (acak % 9 < max(2, (bass + 1) / 2)) kotak(x, y, 3, dentum > 3 ? 4 : 3);
    else titik(x + 1, y + 1);
  }
}
void gambarPacman(int p) {
  kotak(p + 1, 0, 5, 8);
  kotak(p, 1, 7, 6);
  hapusTitik(p + 3, 1);
  if ((fase / 3) % 2)
    for (int k = 0; k < 4; k++)
      for (int y = 3 - k / 2; y <= 4 + k / 2; y++) hapusTitik(p + 3 + k, y);
}
void animPacman() {
  int p = (int)((fase / 2) % 48) - 8;
  for (int x = 0; x < 32; x++)
    if (x > p + 7 && x % 4 == 0) kotak(x, 3, 1, dentum > 3 ? 3 : 2);
  gambarPacman(p);
}
void animRadar() {
  int p = fase % 40;
  for (int y = 0; y < 8; y++) {
    titik(p - y / 2, y);
    titik(39 - p - y / 2, 7 - y);
  }
  for (int i = 0; i < 16; i++)
    if (halus[i] > 3) kotak(i * 2, (i * 5 + hitungDentum) % 7, 2, dentum > 3 ? 2 : 1);
}
void animUlar() {
  for (int i = 0; i < 24; i++) {
    int x = (fase / 2 + i) % 40 - 4;
    int y = sinus[(x + fase / 4) & 15];
    titik(x, y);
    if (dentum > 3 || i > 20) titik(x, y - 1);
  }
}
void animBola() {
  for (int i = 0; i < 5; i++) {
    int x = (fase / (i % 2 + 1) + i * 13) % 60;
    if (x > 30) x = 60 - x;
    int y = (fase / 2 + i * 3) % 12;
    if (y > 6) y = 12 - y;
    kotak(x, y, 2, 2);
    if (dentum > 3) bingkai(x - 1, y - 1, 4, 4);
  }
}
void animMeteor() {
  for (int i = 0; i < 7; i++) {
    int y = (fase / 2 + i * 5) % 14 - 3;
    int x = (i * 9 + 40 - y) % 34;
    int ekor = dentum > 3 ? 5 : 3;
    for (int e = 0; e < ekor; e++) titik(x + e, y - e);
  }
}

// Isyarat ancang-ancang sebelum animasi musik berganti
void kedipAncangAncang() {
  if ((millis() / 60) % 2 == 0) {
    for (int x = 0; x < 32; x += 2) { titik(x, 0); titik(x, 7); }
  }
}

// ---------- 12. TRANSISI ----------
void efekTransisi() {
  if (transisi == 0) return;
  int t = LAMA_TRANSISI - transisi;
  bool keluar = t < (LAMA_TRANSISI / 2);
  byte progresMax = max((byte)1, (byte)(LAMA_TRANSISI / 2));
  byte tRel = (byte)(((long)(t % progresMax) * 15) / max(1, progresMax - 1));
  int k = halusin(tRel);
  int tEase = keluar ? k : 16 + k;
  uint32_t baru[8];
  memcpy(baru, layar, sizeof(layar));
  memset(layar, 0, sizeof(layar));
  const uint32_t *gambar = keluar ? layarLama : baru;

  if (jenisTransisi == 0) {
    int geser = keluar ? k / 2 + 1 : 7 - k / 2;
    for (int y = geser; y < 8; y++) layar[y] = gambar[y - geser];
  }
  else if (jenisTransisi == 2) {
    int p = tEase * 40 / 31 - 8;
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 32; x++) {
        if (x < p && ((baru[y] >> x) & 1)) titik(x, y);
        if (x > p + 7 && ((layarLama[y] >> x) & 1)) titik(x, y);
      }
    gambarPacman(p);
  }
  else {
    int radius = keluar ? 18 - k * 19 / 15 : k * 19 / 15;
    int tepi = keluar ? k : 15 - k;
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 32; x++) {
        bool ada = (gambar[y] >> x) & 1;
        if (jenisTransisi == 1) {
          int d = abs(x * 2 - 31) / 2 + abs(y * 2 - 7) / 2;
          if ((ada && d < radius) || d == radius) titik(x, y);
        } else if (jenisTransisi == 3) {
          int acak = (x * 7 + y * 13) % 16;
          if (ada && (keluar ? acak > k : acak <= k)) titik(x, y);
          if (acak == k && (x + y) % 3 == 0) titik(x, y);
        } else {
          if (x == tepi || x == 31 - tepi) titik(x, y);
          else if (ada && x > tepi && x < 31 - tepi) titik(x, y);
        }
      }
  }
  transisi--;
}

// ---------- 13. MODE MUSIK & MODE BICARA ----------
void modeMusik() {
  bool akanGanti = gantiTerakhir != 0
                 && millis() - gantiTerakhir >= LAMA_GAYA - ANCANG_ANCANG
                 && millis() - gantiTerakhir < LAMA_GAYA;

  if (gantiTerakhir == 0 || millis() - gantiTerakhir >= LAMA_GAYA) gantiGaya();

  int bass = (suara[0] + suara[1] + suara[2]) / 3;
  int naik = dentum > 3 ? 2 : 0;

  switch (gaya) {
    case 0: case 1: case 2: case 3: animEqualizer(naik); break;
    case 4:  animCermin(naik);    break;
    case 5:  animTabrakan(naik);  break;
    case 6:  animOmbak(bass);     break;
    case 7:  animCincin();        break;
    case 8:  animSpeaker();       break;
    case 9:  animRobot();         break;
    case 10: animKembangApi();    break;
    case 11: animHujan();         break;
    case 12: animTerowongan();    break;
    case 13: animDNA();           break;
    case 14: animGaris();         break;
    case 15: animBintang();       break;
    case 16: animCatur(bass);     break;
    case 17: animHati();          break;
    case 18: animLaser();         break;
    case 19: animBlok(bass);      break;
    case 20: animPacman();        break;
    case 21: animRadar();         break;
    case 22: animUlar();          break;
    case 23: animBola();          break;
    case 24: animMeteor();        break;
  }
  efekTransisi();

  if (akanGanti && transisi == 0) kedipAncangAncang();
}

// Dipanggil terus-menerus selama py.py mendeteksi ada yang ngomong di Discord
void modeBicara() {
  gaya = 9;              // tetap pakai bentuk robot
  animRobot();
  efekTransisi();
}

// ---------- 14. PROGRAM UTAMA ----------
void setup() {
  Serial.begin(115200);
  myDisplay.begin();
  myDisplay.setIntensity(TERANG_DASAR);
  myDisplay.displayClear();
  mx = myDisplay.getGraphicObject();

  randomSeed(analogRead(A0));
  for (int i = 0; i < 32; i++) tetes[i] = -random(0, 12);
  for (byte i = 0; i < JUMLAH_GAYA; i++) gayaAktif[i] = true;

  int j, m, d;
  sscanf(__TIME__, "%d:%d:%d", &j, &m, &d);
  waktu = j * 3600L + m * 60L + d;
  detikTerakhir = millis();
}

void loop() {
  bacaSerial();
  hitungWaktu();

  if (millis() - frameTerakhir < 30) return;
  frameTerakhir = millis();

  fase += dentum > 2 ? 3 : 1;
  olahSuara();
  deteksiDentum();

  // Kalau mode baru saja berubah (musik <-> bicara), picu transisi masuk
  if (modeAudio != modeAudioLama) {
    transisi = LAMA_TRANSISI;
    jenisTransisi = (modeAudio == 1) ? 4 : pilihTransisi(gaya);
    modeAudioLama = modeAudio;
  }

  if (transisi == 0) memcpy(layarLama, layar, sizeof(layar));
  memset(layar, 0, sizeof(layar));

  if (adaMusik && modeAudio == 1) modeBicara();
  else if (adaMusik) modeMusik();
  else modeJam();

  bool hentak = adaMusik && dentum > 3;
  mx->control(MD_MAX72XX::INTENSITY, hentak ? TERANG_DENTUM : TERANG_DASAR);
  tampil();
  if (dentum > 0) dentum--;
}
