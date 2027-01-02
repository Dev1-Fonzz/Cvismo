# Inventori ciri

A: dilaksanakan dan diuji (host, pelayar atau emulator; bermaksud logik, bukan radio). B: dilaksanakan, belum disahkan pada perkakasan. C: separa. D: tiada. E: eksperimen. F: tidak disokong perkakasan.

| Modul | Ciri | Kelas | Nota |
|---|---|---|---|
| CSI | Tangkapan LLTF, tapis BSSID | B | |
| CSI | Baris gilir dan kiraan buangan | B | Limpahan tidak diuji |
| DSP | Amplitud, fasa, jalur, gerakan, kalibrasi automatik | A | Isyarat sintetik dan rakaman pihak ketiga; ketepatan tidak diukur |
| DSP | Entiti, nafas, jatuh | E | |
| DSP | Sebaran lengah, faktor K, kelajuan | E | Anggaran |
| HUB | Keadaan, penimbal bingkai, tamat tempoh nod | A | Emulator |
| HUB | Kehadiran 24 jam, kejadian | B | RAM sahaja |
| RADIO | Format paket, HMAC, tolak ulangan kekal selepas but | A | Ujian host |
| RADIO | Pasangan dengan kod, saluran 0-83 | A / B | Kod dan API diuji; radio sebenar tidak |
| RADIO | Penghantaran nod ke gateway | B | |
| NRF24 | Pemacu SPI, imbasan spektrum, statistik | B | |
| NETWORK | Persediaan AP, STA, sambung semula, hotspot pemulihan | B | |
| NETWORK | cvismo.local | A / B | Penjawab DNS diuji; multicast sebenar tidak |
| NETWORK | Imbasan WiFi dan ARP | B | |
| CONFIG | Persediaan, kekal selepas putus kuasa | A | Emulator |
| CONFIG | Reset kilang (BOOT) | B | |
| WEB | API, pengesahan input, had saiz, header keselamatan | A | Emulator dan host |
| AUTH | PBKDF2, sesi, CSRF, sekatan cubaan | A | Emulator |
| OTA | Tandatangan, anti turun versi, tolak fail rosak, upload terputus, rollback crash, sejarah | A | Emulator; flash sebenar B |
| OTA | Naik taraf daripada 1.1.0 dengan tetapan kekal | A | Emulator |
| OTA | Kemas kini dalam talian melalui manifest | A | Chromium dengan pelayan tiruan; GitHub sebenar B |
| DSP | Skor kualiti, keyakinan, had boleh laras, tolak lonjakan | A | Ujian host |
| DATA | Eksperimen, butiran sesi, sandaran set data | A | Chromium |
| DASHBOARD | 10 tab, BM/EN, telefon dan desktop | A | Chromium dengan API tiruan |
| DASHBOARD | Safari iOS, Firefox, WebView Android | B | Tidak diuji |
| DASHBOARD | Sandbox 3D, editor, ganti tanpa WebGL | A | WebGL perisian; prestasi telefon B |
| RECORDING | Rakam, kekal, main semula, eksport, import, banding | A | Chromium |
| TESTING | Host, pelayar, QEMU | A | CI GitHub belum pernah dijalankan |
| DASHBOARD | Mod simulasi 3D berlabel, putar, skala | A | Model garis lurus |
| - | HTTPS, Secure Boot, flash disulitkan | D | Lihat laporan keselamatan |
| - | Kedudukan orang, bilangan, postur, bentuk rumah, bahan objek | F | |
| - | 5 GHz | F | |
