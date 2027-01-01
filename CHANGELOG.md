# Changelog

## 1.1.0 (2026-12-31), ciri dibekukan

Perubahan yang perlu diberi perhatian:
- ESP32-S3 dibuang: sasaran build, pendawaian dan binari.
- Kunci radio nod kini diterbitkan dengan PBKDF2. **Gateway dan semua nod mesti guna versi yang sama.**
- Format rakaman JSONL lama masih boleh diimport. Jadual partisi sama dengan 1.0.0, jadi OTA dari 1.0.0 boleh digunakan (belum diuji pada perkakasan).

Ditambah:
- Sandbox 3D WebGL dengan editor bilik, simpan ke peranti (`/api/env`) dan fail.
- 9 tab, Bahasa Melayu dan English.
- Rakaman kekal dalam pelayar, main semula, banding, eksport JSON/CSV/JSONL, import dengan CRC32.
- Diagnostik (CPU, tindanan, baris gilir, rangkaian), laporan, sandaran dan pulih.
- Ujian pelayar dan ujian firmware dalam QEMU.

Dibaiki:
- JSON bersarang dalam daripada rangkaian boleh meruntuhkan tindanan sebelum log masuk.
- Kunci radio yang murah untuk diteka daripada paket yang dirakam.
- Garis asas ditulis ke flash terlalu kerap (kini maksimum sekali setiap 10 minit).

## 1.0.0 (2026-12-29)
Dashboard 5 tab, OTA dengan rollback, partisi baharu, imbasan WiFi, ping 50 Hz, imbasan spektrum, lesen MIT. Paparan 3D lama dibuang.

## 0.1.0 hingga 0.6.0 (2026-12-27 hingga 28)
Keluaran awal: sensing CSI, kalibrasi automatik, pemulihan WiFi, cvismo.local, ujian data sebenar.
