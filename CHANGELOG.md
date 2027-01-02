# Changelog

## 2.0.0

Perubahan yang memecahkan keserasian (sebab versi major):
- Kata laluan hotspot umum `cvismo-setup` dibuang. Setiap peranti mempunyai kata laluan rawak (monitor siri, atau Sistem > Akses peranti).
- Kunci radio rawak, dipindahkan dengan kod pasangan. **Semua nod mesti dipasangkan semula.**
- Dashboard hanya menerima firmware bertandatangan dengan kunci dalam `keys/ota_public.pem`.
- Tetapan disimpan dalam rekod baharu; rekod 1.1.0 dikekalkan supaya rollback tidak memadam persediaan.
- API versi 2 (tambahan sahaja; laluan lama kekal).

Ditambah:
- Pusat Firmware: semakan fail, kemas kini dalam talian (manifest, SHA-256), anti turun versi, sejarah, pautan nod.
- Perlindungan ulangan paket yang kekal selepas but semula dan gagal tertutup jika storan rosak.
- Eksperimen, butiran sesi, pustaka bertapis, sandaran dan pulih set data, penunjuk storan.
- Mod Simulasi 3D, lantai, siling, putar, skala, pandangan perspektif, legenda jenis data.
- Skor kualiti, keyakinan, had pengesanan, tolak lonjakan mustahil, sejarah sambungan nod.
- Diagnostik: kiraan sebab but, storan tetapan, statistik radio.

Dibaiki:
- Ulangan paket radio lama diterima selepas gateway but semula.
- Kunci radio boleh diteka daripada kata laluan WiFi yang lemah.

## 1.1.0, ciri dibekukan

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

## 1.0.0
Dashboard 5 tab, OTA dengan rollback, partisi baharu, imbasan WiFi, ping 50 Hz, imbasan spektrum, lesen MIT. Paparan 3D lama dibuang.

## 0.1.0 hingga 0.6.0
Keluaran awal: sensing CSI, kalibrasi automatik, pemulihan WiFi, cvismo.local, ujian data sebenar.
