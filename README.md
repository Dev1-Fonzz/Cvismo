# Cvismo 1.1.0

Instrumen sumber terbuka (MIT) untuk sensing WiFi CSI pada **ESP32 klasik (ESP32-WROOM-32, flash 4 MB)**, dengan nod nRF24L01+ (pilihan) dan dashboard dalam pelayar.

> Status keluaran: **ciri dibekukan**, tetapi **NOT READY** untuk dianggap stabil. Firmware belum diuji pada perkakasan sebenar dan ketepatan pengesanan belum diukur. Lihat [laporan ujian](docs/TEST_REPORT.md).

## Kebolehan

- CSI sebenar: amplitud, fasa, air terjun, spektrum turun naik, Doppler, profil lengah, korelasi.
- Kehadiran dan aktiviti dengan kalibrasi automatik; nafas dan jatuh (eksperimen).
- Sandbox 3D WebGL: editor bilik, dinding, objek, kedudukan peranti, data pautan sebenar atau rakaman.
- Rakaman dalam pelayar, main semula, banding sesi, eksport JSON/JSONL/CSV, import dengan semakan CRC32.
- Laporan nod nRF24 dan imbasan spektrum 2.4 GHz.
- Diagnostik, sandaran tetapan paparan, OTA dengan rollback, `http://cvismo.local`.
- Bahasa Melayu dan English. Berfungsi tanpa internet; tiada pustaka atau fon luar.

Jika data tidak cukup, nilai dipaparkan `--`. Cvismo tidak melukis orang dan tidak mengetahui kedudukan sesiapa.

## Mula

1. Flash `cvismo-merged-full.bin` pada alamat **0x0**: `esptool.py --chip esp32 write_flash 0x0 cvismo-merged-full.bin`
2. Sambung ke WiFi `Cvismo Radar XXXX` (kata laluan `cvismo-setup`), buka `http://192.168.4.1`.
3. Pilih WiFi rumah, cipta kata laluan admin, kemudian buka `http://cvismo.local`.

Butiran: [manual pengguna](docs/USER_MANUAL.md). Pendawaian nRF24: [docs/WIRING.md](docs/WIRING.md).

## Bina

GitHub: muat naik kandungan ZIP ke akar repositori (termasuk `.github`), tab **Actions**, muat turun artifact `cvismo-merged-full`. Tag `v1.1.0` menerbitkan Release.

Tempatan (ESP-IDF v5.3.2):

    idf.py set-target esp32 build
    sh tools/merge.sh

## Uji

    sh tests/run.sh                                   # DSP, API, matematik dashboard, terjemahan
    python3 tests/browser/mock.py &                   # pelayan tiruan (ujian sahaja)
    node tests/browser/run.js                         # perlu Playwright + Chromium
    idf.py -C tests/qemu set-target esp32 build       # perlu QEMU Espressif
    python3 tests/qemu/run.py tests/qemu/build

## Dokumen

[Manual](docs/USER_MANUAL.md) · [API](docs/API.md) · [Arkitektur](docs/ARCHITECTURE.md) · [Pendawaian](docs/WIRING.md) · [Inventori ciri](docs/FEATURE_INVENTORY.md) · [Had diketahui](docs/KNOWN_LIMITATIONS.md) · [Keselamatan](docs/SECURITY_REPORT.md) · [Ujian](docs/TEST_REPORT.md) · [Prestasi](docs/PERFORMANCE.md) · [Rujukan](docs/REFERENCES.md) · [Changelog](CHANGELOG.md) · [Lesen pihak ketiga](THIRD_PARTY_NOTICES.md)
