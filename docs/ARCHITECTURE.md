# Arkitektur

    Router 2.4 GHz  <- ping 40/s -  ESP32 (gateway)  -> HTTP dashboard -> pelayar
          ^                             ^
          |                             | nRF24, 32 bait, HMAC, ~1 s
          +------- ping -------  ESP32 (nod 1..6)

| Komponen | Tanggungjawab |
|---|---|
| config | NVS: tetapan, hash, blob (garis asas) |
| net | AP persediaan, sambungan STA, ping pencetus CSI |
| csi | Callback CSI, baris gilir ke tugas DSP |
| dsp | C mudah alih: 8 kumpulan subcarrier, 10 Hz, gerakan, pernafasan, entiti |
| hub | Keadaan dikongsi dengan mutex |
| radio | Pemacu nRF24 dan format paket |
| web | Aset tertanam, pengesahan, API |

## Aliran isyarat

1. Ambil 64 subcarrier LLTF daripada bingkai router sahaja.
2. Normalkan dengan purata bingkai (buang kesan AGC), kumpul kepada 8 jalur, sampel 10 Hz.
3. Gerakan = sisihan piawai 2 s; ambang berskala dengan hingar bilik kosong.
4. Pernafasan = puncak 0.1-0.5 Hz dalam tetingkap 30 s, keyakinan minimum 0.50.

## Automatik

Lantai hingar = tahap gerakan paling tenang. Selepas 60 s tenang, 30 s terakhir menjadi garis asas. Entiti: ada pernafasan atau gerakan tidak berirama = manusia; irama tetap 0.6-4 Hz = mesin; beza statik tanpa gerakan = ruang berubah. Orang yang sangat diam tanpa pernafasan dikesan boleh tersalah diserap sebagai keadaan biasa.

## Fizik: had satu pautan

Satu pemancar, satu penerima satu antena, lebar jalur 20 MHz: resolusi jarak bistatik sekitar 15 m dan tiada maklumat sudut. Bentuk rumah dan objek tidak boleh dibina daripadanya. nRF24 hanya mengangkut data.

## Skema

Partisi: nvs 0x9000, factory 0x10000 (2 MB), store 0x210000 (256 KB, garis asas).

## Menambah fitur

Algoritma baharu masuk `components/dsp` dengan ujian dalam `tests/`. Route baharu ditambah dalam jadual `api_register`. `www/scene.js` pemapar WebGL2, `www/app.js` logik halaman.
