=====================================================
 JAM + ANIMASI MUSIK + DETEKSI BICARA DISCORD
=====================================================

ISI PAKET
---------
arduino/jam_animasi_musik.ino   -> sketch untuk Arduino (upload lewat Arduino IDE)
python/py.py                    -> skrip yang jalan di laptop (Windows)
python/config.json              -> pengaturan tersimpan (dibuat/diubah otomatis)
python/web/                     -> website pengaturan (dilayani otomatis oleh py.py)
README.txt                      -> file ini

CARA PASANG
-----------
1. Buka arduino/jam_animasi_musik.ino di Arduino IDE, install library
   MD_Parola dan MD_MAX72xx (Library Manager), lalu upload ke Arduino.

2. Di laptop (Windows), install dependensi Python:
     pip install pyserial soundcard numpy pycaw comtypes
   (pycaw + comtypes hanya dipakai untuk deteksi "lagi ngomong di Discord";
    kalau gagal terpasang, skrip tetap jalan normal tanpa fitur itu.)

3. Jalankan:
     python python/py.py
   lalu buka di browser:
     http://127.0.0.1:8765
   Itu adalah website pengaturannya. Ubah apa saja, klik
   "Simpan & Kirim ke Arduino" -> langsung diterapkan, tanpa upload ulang
   sketch Arduino.

APA YANG BISA DIATUR DARI WEBSITE
----------------------------------
- Port Arduino (atau "auto")
- Nama proses yang dianggap "lagi ngomong" (default Discord.exe) + sensitivitas
- Durasi tiap animasi musik, lama transisi, jeda hening, ancang-ancang berkedip
- Kecerahan dasar & saat beat
- 25 animasi musik: aktifkan/nonaktifkan satu-satu

BATASAN YANG PERLU DIKETAHUI (JUJUR, BIAR TIDAK BINGUNG NANTI)
-----------------------------------------------------------------
1. "Lagi ngomong di Discord" dideteksi dari LEVEL AUDIO proses Discord.exe
   di Windows (lewat pycaw), bukan dari mendengarkan isi suaranya.
   Ini HANYA jalan di Windows.

2. "YouTube Music" TIDAK dideteksi secara spesifik berbeda dari suara lain.
   Windows cuma bisa membedakan per-APLIKASI (proses), bukan per-TAB
   browser, jadi tidak mungkin membedakan tab YouTube Music dari tab
   browser lain. Solusi yang dipakai di sini: py.py mengenali 2 kondisi saja
     - "lagi ngomong" (proses yang kamu set, default Discord.exe)
     - "selain itu" -> dianggap musik, pakai 25 animasi equalizer seperti biasa
   Kalau kamu memakai aplikasi YouTube Music yang berdiri sendiri (bukan tab
   browser, misalnya PWA "YouTube Music" yang di-install sebagai app sendiri),
   secara teknis itu BISA dideteksi dengan cara yang sama seperti Discord
   (proses sendiri) -- kalau mau fitur itu, beri tahu saya nama proses .exe-nya
   dan saya bisa tambahkan sebagai mode ketiga.

3. Teks Jepang / huruf apa pun TIDAK ditampilkan di LED matrix ini.
   Layarnya cuma 8 piksel tinggi -- itu cukup untuk angka besar (jam) dan
   animasi, tapi tidak cukup untuk kanji/hiragana yang perlu resolusi jauh
   lebih tinggi supaya terbaca. Bahkan huruf Latin pun akan sangat kecil dan
   kurang nyaman dibaca di ketinggian segitu.

4. Kode Arduino & Python ini saya tulis dan saya cek sintaksnya, tapi TIDAK
   saya compile di Arduino IDE sungguhan atau tes di hardware asli (saya
   tidak punya akses ke board/matrix fisik Anda). Kemungkinan ada hal kecil
   yang perlu disesuaikan setelah di-upload -- wajar untuk kode sebesar ini,
   dan silakan kirim pesan error-nya kalau ada, saya bantu perbaiki.

PROTOKOL SERIAL (untuk referensi, kalau mau dikembangkan sendiri)
-------------------------------------------------------------------
Marker 255 = FRAME DATA (dikirim terus-menerus saat jalan):
  255, mode(1 byte: 0=musik 1=bicara), suara[16], jam, menit, detik

Marker 254 = FRAME SETTING (dikirim saat pengaturan berubah / saat start):
  254, bitmaskAnimasi(4 byte, LSB dulu), lamaGaya(2 byte, MSB dulu),
  lamaTransisi(1 byte), jedaHening(2 byte, MSB dulu),
  ancangAncang(2 byte, MSB dulu), terangDasar(1 byte), terangDentum(1 byte)
