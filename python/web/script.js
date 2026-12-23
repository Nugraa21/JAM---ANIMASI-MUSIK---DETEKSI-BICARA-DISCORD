const bidang = [
  "port_arduino", "nama_proses_bicara", "ambang_bicara", "tahan_bicara_ms",
  "lama_gaya_ms", "lama_transisi_frame", "jeda_hening_ms", "ancang_ancang_ms",
  "terang_dasar", "terang_dentum",
];

const el = (id) => document.getElementById(id);

function isiAnimasi(namaGaya, aktifList) {
  const wadah = el("daftarAnimasi");
  wadah.innerHTML = "";
  namaGaya.forEach((nama, i) => {
    const kartu = document.createElement("div");
    kartu.className = "kartu-animasi";
    kartu.innerHTML = `
      <canvas class="preview" data-jenis="gaya" data-idx="${i}" width="224" height="56"></canvas>
      <div class="kartu-footer">
        <span class="nomor">#${String(i).padStart(2, "0")}</span>
        <span class="nama">${nama}</span>
        <label class="toggle" title="Aktif / nonaktif">
          <input type="checkbox" data-idx="${i}" ${aktifList[i] ? "checked" : ""} />
          <span class="slider"></span>
        </label>
      </div>
    `;
    wadah.appendChild(kartu);
    const canvas = kartu.querySelector("canvas");
    window.Pratinjau.daftarkan(canvas, "gaya", i);
  });
}

function ambilAnimasiAktif() {
  return Array.from(document.querySelectorAll("#daftarAnimasi input[type=checkbox]"))
    .sort((a, b) => Number(a.dataset.idx) - Number(b.dataset.idx))
    .map((cb) => cb.checked);
}

function perbaruiOutput() {
  el("out_ambang_bicara").textContent = Number(el("ambang_bicara").value).toFixed(3);
  el("out_terang_dasar").textContent = el("terang_dasar").value;
  el("out_terang_dentum").textContent = el("terang_dentum").value;
}

async function muatConfig() {
  const res = await fetch("/api/config");
  const cfg = await res.json();
  bidang.forEach((k) => {
    if (cfg[k] !== undefined) el(k).value = cfg[k];
  });
  isiAnimasi(cfg._nama_gaya || [], cfg.animasi_aktif || []);
  perbaruiOutput();
}

async function simpanConfig(ev) {
  ev.preventDefault();
  const data = {};
  bidang.forEach((k) => {
    const elemen = el(k);
    data[k] = elemen.type === "number" || elemen.type === "range"
      ? Number(elemen.value)
      : elemen.value;
  });
  data.animasi_aktif = ambilAnimasiAktif();

  const pesan = el("pesanSimpan");
  pesan.textContent = "Menyimpan...";
  pesan.className = "";
  try {
    const res = await fetch("/api/config", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(data),
    });
    const hasil = await res.json();
    if (hasil.ok) {
      pesan.textContent = "Tersimpan & dikirim ke Arduino ✔";
    } else {
      pesan.textContent = "Gagal: " + (hasil.pesan || "tidak diketahui");
      pesan.className = "gagal";
    }
  } catch (e) {
    pesan.textContent = "Gagal menghubungi py.py (apakah skripnya sedang jalan?)";
    pesan.className = "gagal";
  }
  setTimeout(() => (pesan.textContent = ""), 4000);
}

async function perbaruiStatus() {
  try {
    const res = await fetch("/api/status");
    const s = await res.json();
    const modeBox = el("statusMode");
    const label = { musik: "🎵 Musik", bicara: "🗣️ Lagi Ngomong", hening: "🕒 Hening", memulai: "memulai..." };
    modeBox.textContent = label[s.mode] || s.mode;
    modeBox.className = "led-status " + s.mode;
    el("statusPort").textContent = s.port ? `Port: ${s.port}` : "";
  } catch (e) {
    el("statusMode").textContent = "tidak terhubung ke py.py";
    el("statusMode").className = "led-status putus";
  }
}

document.addEventListener("DOMContentLoaded", () => {
  // kartu pratinjau khusus (robot bicara & jam) yang sudah ada langsung di index.html
  document.querySelectorAll('canvas[data-jenis="bicara"], canvas[data-jenis="jam"]').forEach((canvas) => {
    window.Pratinjau.daftarkan(canvas, canvas.dataset.jenis, null);
  });

  muatConfig();
  el("formPengaturan").addEventListener("submit", simpanConfig);
  el("btnSemua").addEventListener("click", () => {
    document.querySelectorAll("#daftarAnimasi input[type=checkbox]").forEach((cb) => (cb.checked = true));
  });
  el("btnTidakAda").addEventListener("click", () => {
    document.querySelectorAll("#daftarAnimasi input[type=checkbox]").forEach((cb) => (cb.checked = false));
  });
  el("btnJeda").addEventListener("click", (ev) => {
    const jeda = !window.Pratinjau.jedaAktif();
    window.Pratinjau.setJeda(jeda);
    ev.target.textContent = jeda ? "▶ Lanjutkan Semua Pratinjau" : "⏸ Jeda Semua Pratinjau";
  });
  ["ambang_bicara", "terang_dasar", "terang_dentum"].forEach((id) => {
    el(id).addEventListener("input", perbaruiOutput);
  });
  perbaruiStatus();
  setInterval(perbaruiStatus, 1500);
});
