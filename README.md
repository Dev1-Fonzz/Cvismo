# Cvismo 2.0.0

Platform sumber terbuka (MIT) untuk sensing dan eksperimen isyarat WiFi CSI pada **ESP32 klasik (ESP32-WROOM-32, flash 4 MB)**, dengan nod nRF24L01+ (pilihan) dan dashboard dalam pelayar.

> Status: **NOT READY** sebagai keluaran stabil. Ujian host, pelayar dan emulator lulus, tetapi firmware belum dijalankan pada perkakasan sebenar dan ketepatan pengesanan belum diukur. Lihat [laporan ujian](docs/TEST_REPORT.md).

## Apa itu Cvismo

Apabila orang bergerak, isyarat WiFi antara router dan ESP32 berubah. Cvismo membaca perubahan itu (CSI) dan memaparkannya dalam pelayar telefon atau komputer. Tiada kamera dan tiada mikrofon.

## Paparan

Gambar di bawah ialah dashboard sebenar yang dijalankan dengan **data contoh** (server tiruan dan rakaman CSI untuk ujian), bukan ukuran daripada peranti anda.

### Ringkasan

![Ringkasan: status pengesanan, kualiti isyarat dan kehadiran 24 jam](docs/images/ringkasan.png)

### Sandbox 3D

![Sandbox 3D: bilik, dinding, perabot, router dan ESP32](docs/images/sandbox-3d.png)

### Makmal Isyarat

![Makmal Isyarat: amplitud, fasa dan air terjun CSI](docs/images/makmal-isyarat.png)

### Pusat Firmware

![Pusat Firmware: versi semasa, muat naik dan kemas kini dalam talian](docs/images/pusat-firmware.png)

### Di telefon

<img src="docs/images/telefon.png" alt="Dashboard pada skrin telefon" width="300">

## Yang anda perlukan

- Satu board ESP32-WROOM-32 (ESP32 klasik, flash 4 MB) dan kabel USB data.
- Router WiFi 2.4 GHz.
- Pilihan: nod ESP32 tambahan dengan modul nRF24L01+ ([pendawaian](docs/WIRING.md)).

## Kebolehan

- CSI sebenar: amplitud, fasa, air terjun, spektrum turun naik, Doppler, profil lengah, korelasi.
- Kecerdasan isyarat: kalibrasi automatik, skor kualiti, keyakinan keputusan, had pengesanan boleh laras, tolak lonjakan mustahil.
- Sandbox 3D WebGL: editor bilik, putar dan skala, lantai dan siling, data sebenar, main semula, dan mod Simulasi yang dilabel.
- Eksperimen dan set data: sesi, metadata, sandaran penuh, eksport JSON/JSONL/CSV, semakan CRC32.
- Makmal radio: saluran, pasangan nod, statistik, sejarah sambungan, imbasan tenaga 2.4 GHz.
- Pusat firmware: muat naik bertandatangan (ECDSA P-256), kemas kini dalam talian daripada manifest pilihan anda, sejarah, rollback.
- Kata laluan hotspot unik setiap peranti; kunci radio rawak.
- Bahasa Melayu dan English. Berfungsi tanpa internet (kecuali kemas kini dalam talian).

Jika data tidak cukup, nilai dipaparkan `--`. Cvismo tidak melukis orang dan tidak mengetahui kedudukan sesiapa.

## Mula

1. Flash `cvismo-merged-full.bin` pada alamat **0x0**.
2. Buka monitor siri (115200 baud) dan baca **kata laluan hotspot** peranti.
3. Sambung ke WiFi `Cvismo Radar XXXX`, buka `http://192.168.4.1`, pilih WiFi rumah, cipta kata laluan admin.
4. Buka `http://cvismo.local`.

[Bina dan flash](docs/BUILD.md) · [Manual](docs/USER_MANUAL.md) · [Naik taraf daripada 1.1.0](docs/OTA.md#naik-taraf-daripada-110)

## Struktur

| Folder | Isi |
|---|---|
| `components/` | config, csi, dsp, hub, net, radio, web (API, OTA, dashboard dalam `www/`) |
| `main/` | Permulaan firmware |
| `keys/` | Kunci **awam** untuk menyemak firmware |
| `tools/` | Tandatangan, manifest, gabung imej, semakan rahsia |
| `tests/` | Host, pelayar, QEMU |
| `docs/` | Dokumentasi |

## Dokumen

[Perkakasan](docs/HARDWARE.md) · [Pendawaian](docs/WIRING.md) · [Bina dan flash](docs/BUILD.md) · [OTA dan keluaran](docs/OTA.md) · [Pemulihan](docs/RECOVERY.md) · [Manual](docs/USER_MANUAL.md) · [Penyelesaian masalah](docs/TROUBLESHOOTING.md) · [API](docs/API.md) · [Arkitektur](docs/ARCHITECTURE.md) · [Keselamatan](docs/SECURITY_REPORT.md) · [Ujian](docs/TEST_REPORT.md) · [Laporan build](docs/PERFORMANCE.md) · [Inventori ciri](docs/FEATURE_INVENTORY.md) · [Had diketahui](docs/KNOWN_LIMITATIONS.md) · [Rujukan](docs/REFERENCES.md) · [Changelog](CHANGELOG.md) · [Lesen pihak ketiga](THIRD_PARTY_NOTICES.md)
