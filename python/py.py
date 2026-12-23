# =====================================================
#  py.py - pengirim data suara & kontrol ke Arduino
#
#  - Spektrum 16 pita dari audio sistem (loopback speaker) -> dipakai untuk
#    animasi musik (YouTube Music / apa saja yang bukan "lagi ngomong")
#  - Deteksi "lagi ngomong" dari proses tertentu (default Discord.exe) lewat
#    level audio per-aplikasi Windows -> animasi robot bicara di Arduino
#  - Web server bawaan (tanpa Flask) untuk website pengaturan di folder web/
#  - Baca/tulis pengaturan di config.json, kirim ke Arduino tiap kali berubah
#
#  CATATAN PENTING:
#  - Deteksi "lagi ngomong" HANYA jalan di Windows (pakai pycaw + comtypes).
#    Kalau pycaw tidak ada / bukan Windows, fitur ini otomatis nonaktif dan
#    skrip tetap jalan normal sebagai visualizer musik biasa.
#  - "YouTube Music" tidak dideteksi spesifik (itu cuma tab di browser, tidak
#    bisa dibedakan dari tab lain). Yang dideteksi hanya proses "bicara"
#    (Discord), selain itu dianggap mode musik.
# =====================================================

import sys
import os
import json
import time
import threading
import warnings
import http.server
from http import HTTPStatus

import numpy as np
import serial
import serial.tools.list_ports
import soundcard as sc

warnings.filterwarnings("ignore", category=sc.SoundcardRuntimeWarning)

RATE = 44100
BLOK = 1024
FFT = 2048

FOLDER_SKRIP = os.path.dirname(os.path.abspath(__file__))
PATH_CONFIG = os.path.join(FOLDER_SKRIP, "config.json")
FOLDER_WEB = os.path.join(FOLDER_SKRIP, "web")

NAMA_GAYA = [
    "Equalizer Tebal", "Equalizer Dari Atas", "Equalizer Tipis + Puncak", "Equalizer Balok",
    "Gelombang Mekar", "Batang Bertabrakan", "Ombak Ganda", "Cincin Berlian",
    "Dua Speaker", "Robot Mengangguk", "Kembang Api", "Hujan",
    "Terowongan", "Pilinan DNA", "Garis Gelombang", "Bintang Melesat",
    "Papan Catur", "Tiga Hati", "Laser Miring", "Blok Acak",
    "Pacman", "Radar Berputar", "Ular Meliuk", "Bola Memantul", "Meteor Jatuh",
]

DEFAULT_CONFIG = {
    "port_arduino": "auto",
    "nama_proses_bicara": "Discord.exe",
    "ambang_bicara": 0.03,
    "tahan_bicara_ms": 400,
    "lama_gaya_ms": 5000,
    "lama_transisi_frame": 32,
    "jeda_hening_ms": 300,
    "ancang_ancang_ms": 250,
    "terang_dasar": 1,
    "terang_dentum": 5,
    "animasi_aktif": [True] * len(NAMA_GAYA),
}

# ---------- status & konfigurasi dipakai bersama oleh thread audio & thread web ----------
kunci = threading.Lock()
status_bersama = {
    "mode": "memulai",       # "musik" | "bicara" | "hening" | "memulai"
    "level_bicara": 0.0,
    "gaya_saat_ini": None,
    "port": None,
    "pycaw_tersedia": False,
    "pesan": "",
}


def muat_config():
    if not os.path.exists(PATH_CONFIG):
        simpan_config(DEFAULT_CONFIG)
        return dict(DEFAULT_CONFIG)
    try:
        with open(PATH_CONFIG, "r", encoding="utf-8") as f:
            cfg = json.load(f)
    except Exception:
        cfg = {}
    gabung = dict(DEFAULT_CONFIG)
    gabung.update(cfg)
    # pastikan daftar animasi_aktif panjangnya selalu pas
    aktif = gabung.get("animasi_aktif", [])
    if not isinstance(aktif, list) or len(aktif) != len(NAMA_GAYA):
        aktif = (aktif + [True] * len(NAMA_GAYA))[:len(NAMA_GAYA)]
    gabung["animasi_aktif"] = [bool(x) for x in aktif]
    return gabung


def simpan_config(cfg):
    with open(PATH_CONFIG, "w", encoding="utf-8") as f:
        json.dump(cfg, f, indent=2, ensure_ascii=False)


# ---------- deteksi "lagi ngomong" lewat level audio proses tertentu (Windows) ----------
try:
    from pycaw.pycaw import AudioUtilities, IAudioMeterInformation
    PYCAW_OK = True
except Exception:
    PYCAW_OK = False

status_bersama["pycaw_tersedia"] = PYCAW_OK
if not PYCAW_OK:
    print("[info] pycaw tidak tersedia -> deteksi 'lagi ngomong di Discord' dimatikan.")
    print("       Install dengan: pip install pycaw comtypes  (Windows saja)")


def level_proses(nama_proses):
    """Peak level (0.0 - 1.0) audio yang sedang keluar dari proses tertentu.
    None kalau proses tidak ditemukan / gagal baca."""
    if not PYCAW_OK:
        return None
    try:
        tertinggi = None
        for sesi in AudioUtilities.GetAllSessions():
            proses = sesi.Process
            if not proses:
                continue
            if proses.name().lower() != nama_proses.lower():
                continue
            try:
                meter = sesi._ctl.QueryInterface(IAudioMeterInformation)
                nilai = meter.GetPeakValue()
            except Exception:
                continue
            if tertinggi is None or nilai > tertinggi:
                tertinggi = nilai
        return tertinggi
    except Exception:
        return None


# ---------- komunikasi serial ke Arduino ----------
def cari_port():
    daftar = list(serial.tools.list_ports.comports())
    for p in daftar:
        teks = p.description.lower()
        if any(k in teks for k in ("arduino", "ch340", "cp210", "usb serial", "usb-serial")):
            return p.device
    print("Port Arduino tidak ketemu otomatis. Port yang ada:")
    for p in daftar:
        print(" ", p.device, "-", p.description)
    return None


def buka_arduino(cfg):
    port = cfg.get("port_arduino", "auto")
    if not port or port == "auto":
        port = cari_port()
        if not port:
            if len(sys.argv) > 1:
                port = sys.argv[1]
            else:
                sys.exit("Tidak ada port Arduino. Set manual di website atau: python py.py COMx")
    arduino = serial.Serial(port, 115200, write_timeout=1)
    time.sleep(2)  # Arduino reset saat port dibuka
    with kunci:
        status_bersama["port"] = port
    print(f"Terhubung ke Arduino di {port}")
    return arduino


def kirim_data(arduino, mode, nilai16, jam):
    try:
        arduino.write(bytes([255, mode, *[int(x) for x in nilai16],
                              jam.tm_hour, jam.tm_min, min(jam.tm_sec, 59)]))
    except Exception as e:
        print("[peringatan] gagal kirim data ke Arduino:", e)


def kirim_pengaturan(arduino, cfg):
    bitmask = 0
    for i, aktif in enumerate(cfg["animasi_aktif"]):
        if aktif:
            bitmask |= (1 << i)
    lama_gaya = max(0, min(int(cfg["lama_gaya_ms"]), 65535))
    lama_transisi = max(1, min(int(cfg["lama_transisi_frame"]), 255))
    jeda_hening = max(0, min(int(cfg["jeda_hening_ms"]), 65535))
    ancang = max(0, min(int(cfg["ancang_ancang_ms"]), 65535))
    terang_dasar = max(0, min(int(cfg["terang_dasar"]), 15))
    terang_dentum = max(0, min(int(cfg["terang_dentum"]), 15))

    data = bytes([
        254,
        bitmask & 0xFF, (bitmask >> 8) & 0xFF, (bitmask >> 16) & 0xFF, (bitmask >> 24) & 0xFF,
        (lama_gaya >> 8) & 0xFF, lama_gaya & 0xFF,
        lama_transisi,
        (jeda_hening >> 8) & 0xFF, jeda_hening & 0xFF,
        (ancang >> 8) & 0xFF, ancang & 0xFF,
        terang_dasar,
        terang_dentum,
    ])
    try:
        arduino.write(data)
        print("[info] pengaturan dikirim ke Arduino.")
    except Exception as e:
        print("[peringatan] gagal kirim pengaturan ke Arduino:", e)


# ---------- web server kecil untuk website pengaturan ----------
class HandlerWeb(http.server.BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass  # diam, supaya konsol tidak penuh log HTTP

    def _kirim_json(self, obj, kode=200):
        badan = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(kode)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(badan)))
        self.end_headers()
        self.wfile.write(badan)

    def do_GET(self):
        if self.path == "/api/config":
            with kunci:
                cfg = muat_config()
            cfg["_nama_gaya"] = NAMA_GAYA
            self._kirim_json(cfg)
            return
        if self.path == "/api/status":
            with kunci:
                self._kirim_json(dict(status_bersama))
            return
        # selain /api/..., layani file statis dari folder web/
        path_diminta = self.path.split("?")[0]
        if path_diminta == "/":
            path_diminta = "/index.html"
        path_file = os.path.normpath(os.path.join(FOLDER_WEB, path_diminta.lstrip("/")))
        if not path_file.startswith(os.path.normpath(FOLDER_WEB)):
            self.send_error(HTTPStatus.FORBIDDEN)
            return
        if not os.path.isfile(path_file):
            self.send_error(HTTPStatus.NOT_FOUND)
            return
        tipe = "text/html"
        if path_file.endswith(".css"):
            tipe = "text/css"
        elif path_file.endswith(".js"):
            tipe = "application/javascript"
        with open(path_file, "rb") as f:
            isi = f.read()
        self.send_response(200)
        self.send_header("Content-Type", tipe + "; charset=utf-8")
        self.send_header("Content-Length", str(len(isi)))
        self.end_headers()
        self.wfile.write(isi)

    def do_POST(self):
        if self.path != "/api/config":
            self.send_error(HTTPStatus.NOT_FOUND)
            return
        panjang = int(self.headers.get("Content-Length", 0))
        try:
            data = json.loads(self.rfile.read(panjang).decode("utf-8"))
        except Exception:
            self._kirim_json({"ok": False, "pesan": "JSON tidak valid"}, 400)
            return
        with kunci:
            cfg = muat_config()
            for kunci_cfg in DEFAULT_CONFIG:
                if kunci_cfg in data:
                    cfg[kunci_cfg] = data[kunci_cfg]
            aktif = cfg.get("animasi_aktif", [])
            if not isinstance(aktif, list) or len(aktif) != len(NAMA_GAYA):
                aktif = (list(aktif) + [True] * len(NAMA_GAYA))[:len(NAMA_GAYA)]
            cfg["animasi_aktif"] = [bool(x) for x in aktif]
            simpan_config(cfg)
        self._kirim_json({"ok": True})


def jalankan_web_server():
    os.makedirs(FOLDER_WEB, exist_ok=True)
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 8765), HandlerWeb)
    print("Website pengaturan: http://127.0.0.1:8765")
    server.serve_forever()


# ---------- loop utama: spektrum musik + deteksi bicara + kirim ke Arduino ----------
def main():
    cfg = muat_config()
    arduino = buka_arduino(cfg)
    kirim_pengaturan(arduino, cfg)

    mtime_config = os.path.getmtime(PATH_CONFIG) if os.path.exists(PATH_CONFIG) else 0

    tepi = (np.geomspace(40, 12000, 17) * FFT / RATE).astype(int)
    jendela = np.hanning(FFT)

    bicara_sejak = 0.0   # waktu terakhir level bicara melewati ambang
    cek_bicara_terakhir = 0.0

    while True:
        speaker = sc.default_speaker()
        loopback = sc.get_microphone(id=str(speaker.id), include_loopback=True)
        print(f"Mendengarkan: {speaker.name}  (Ctrl+C untuk berhenti)")

        buffer = np.zeros(FFT)
        acuan = 20.0
        cek_speaker = time.time()

        with loopback.recorder(samplerate=RATE, blocksize=BLOK) as rekam:
            while True:
                # --- muat ulang config kalau diubah dari website ---
                try:
                    m = os.path.getmtime(PATH_CONFIG)
                    if m != mtime_config:
                        mtime_config = m
                        with kunci:
                            cfg = muat_config()
                        kirim_pengaturan(arduino, cfg)
                except FileNotFoundError:
                    pass

                data = rekam.record(numframes=BLOK).mean(axis=1)
                buffer = np.concatenate((buffer[BLOK:], data))
                spek = np.abs(np.fft.rfft(buffer * jendela))

                pita = np.array([spek[a:max(b, a + 1)].max()
                                 for a, b in zip(tepi[:-1], tepi[1:])])
                db = 20 * np.log10(pita + 1e-9)
                acuan = max(db.max(), acuan - 0.1, 10.0)
                nilai_musik = np.clip((db - (acuan - 32)) / 32 * 8, 0, 8).astype(int)
                if np.abs(data).max() < 1e-4:
                    nilai_musik[:] = 0

                # --- cek level bicara (tidak perlu tiap blok, cukup tiap ~100ms) ---
                sekarang = time.time()
                mode = 0
                nilai_kirim = nilai_musik
                if sekarang - cek_bicara_terakhir > 0.1:
                    cek_bicara_terakhir = sekarang
                    level = level_proses(cfg.get("nama_proses_bicara", "Discord.exe"))
                    if level is not None:
                        with kunci:
                            status_bersama["level_bicara"] = round(float(level), 4)
                        if level > float(cfg.get("ambang_bicara", 0.03)):
                            bicara_sejak = sekarang

                tahan = float(cfg.get("tahan_bicara_ms", 400)) / 1000.0
                sedang_bicara = PYCAW_OK and (sekarang - bicara_sejak) < tahan

                if sedang_bicara:
                    mode = 1
                    level = max(0.0, min(1.0, status_bersama.get("level_bicara", 0.0)))
                    dasar = int(round(level * 8))
                    nilai_kirim = [max(0, min(8, dasar + np.random.randint(-1, 2))) for _ in range(16)]

                jam = time.localtime()
                kirim_data(arduino, mode, nilai_kirim, jam)

                with kunci:
                    if sedang_bicara:
                        status_bersama["mode"] = "bicara"
                    elif nilai_musik.max() > 1:
                        status_bersama["mode"] = "musik"
                    else:
                        status_bersama["mode"] = "hening"

                if sekarang - cek_speaker > 2:  # pindah speaker/headphone
                    cek_speaker = sekarang
                    if sc.default_speaker().id != speaker.id:
                        break


if __name__ == "__main__":
    t_web = threading.Thread(target=jalankan_web_server, daemon=True)
    t_web.start()
    try:
        main()
    except KeyboardInterrupt:
        print("\nSelesai")
