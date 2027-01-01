# Kajian repositori rujukan

Disemak pada 2026-12-27 daripada salinan kod sumber. Semakan bermaksud membaca bahagian yang berkaitan, bukan audit penuh.
**Tiada kod sumber daripada mana-mana repositori ini disalin ke dalam Cvismo.**

| Repositori (commit) | Lesen | Perkakasan / kebergantungan | Keputusan |
|---|---|---|---|
| [ruvnet/RuView](https://github.com/ruvnet/RuView) (b7742c9) | MIT; NOTICE menyatakan MIT atau Apache-2.0 | Firmware `esp32-csi-node` disasarkan pada S3/C6/C5 (profil 4 MB ialah S3). Pelayan: Python (numpy, scipy, torch, FastAPI) dan Rust | Tidak diintegrasikan: tidak sesuai untuk ESP32 asal tanpa pelayan |
| [espressif/esp-csi](https://github.com/espressif/esp-csi) (8633d67) | Apache-2.0 | ESP-IDF. Pampasan gain (`esp_csi_gain_ctrl`) hanya S3/C3/C5/C6/C61. `esp-radar` ialah komponen registry berasingan (tidak diperiksa) | Amalan yang sama digunakan: router di-ping, LLTF sahaja, tapis BSSID |
| [RS2002/ESP32-Realtime-System](https://github.com/RS2002/ESP32-Realtime-System) (e9a5b94) | **Tiada fail LICENSE** | Python di PC: PyQt5, torch, OpenCV, MySQL, sambungan serial | Kod dan data tidak boleh disalin |
| [Akshit0203/distributed-wifi-csi-human-sensing](https://github.com/Akshit0203/distributed-wifi-csi-human-sensing) (e1771f8) | Apache-2.0; arkib `RuView-main.zip` di dalamnya berlesen MIT | 2 x ESP32-S3 dan backend RuView (Rust) | Rakaman CSI (MIT) digunakan sebagai data ujian |

## Batasan algoritma yang diperhatikan

- **RS2002, pernafasan** (`breath_detection.py`): memplot beza fasa antara subcarrier 49 dan 15. Tiada pengiraan kadar nafas.
- **RS2002, pencerobohan** (`intrusion_detection.py`): ambang persamaan kosinus atau julat amplitud dipelajari daripada 1000 paket pertama. Jika ada orang semasa tempoh itu, ambang salah.
- **RS2002, aktiviti/gestur**: model pembelajaran mesin di PC; tidak muat pada ESP32 dan bergantung pada data latihan persekitaran asal.
- **esp-csi**: menyediakan pengambilan CSI dan contoh; bukan penentu kedudukan.
- **RuView / Akshit**: keputusan bergantung pada perkakasan S3 dan pelayan luar. Dakwaan ketepatan mereka tidak disahkan oleh projek ini.

## Data ujian

Lihat `tests/data/NOTICE`. Data tidak mempunyai kebenaran sebenar (ground truth), jadi ia menguji kestabilan, bukan ketepatan.
