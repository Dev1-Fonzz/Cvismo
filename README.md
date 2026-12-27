# Cvismo

Pengesanan kehadiran melalui WiFi CSI pada ESP32, dengan nod tambahan melalui nRF24L01+ dan dashboard 3D dalam pelayar.

Versi 0.5.0. Status: **NOT READY untuk kegunaan sebenar** sehingga diuji pada perkakasan (lihat Pengesahan).

## Kebolehan (semua automatik)

- Kalibrasi sendiri apabila suasana tenang.
- Entiti: manusia, mesin berkala, ruang berubah, tidak dikenal pasti.
- Aktiviti, kadar pernafasan dan kemungkinan jatuh (eksperimen).
- Sejarah kejadian, penggera bunyi, senarai peranti pada router.

Tidak boleh: melukis rumah, mengenal bahan atau objek, postur, bilangan orang, atau kedudukan tepat. Haiwan boleh dibaca sebagai manusia.

Cvismo tidak memerlukan 5G atau internet, hanya router yang memancarkan WiFi 2.4 GHz.
nRF24L01+ hanya mengangkut laporan antara peranti.

## Perkakasan

Gateway: 1 x ESP32-WROOM 4 MB. Nod (pilihan, maksimum 6): ESP32 yang sama.

![Wiring diagram Cvismo](docs/wiring.png)

| nRF24L01+PA+LNA | ESP32 |
|---|---|
| VCC | 3.3 V daripada regulator berasingan (modul kosong: bukan 5 V). Papan adapter berregulator: VIN 5 V |
| GND | GND (dikongsi) |
| CE | GPIO4 |
| CSN | GPIO5 |
| SCK | GPIO18 |
| MOSI | GPIO23 |
| MISO | GPIO19 |

Pasang kapasitor 10-100 uF terus pada VCC dan GND modul. Pasang antena sebelum dihidupkan. Pematuhan had kuasa pancaran SKMM adalah tanggungjawab pemasang.

## Bina firmware

1. Muat naik kandungan ZIP ke akar repositori GitHub (termasuk folder `.github`).
2. Tab **Actions**, pilih **Build firmware**, tunggu sehingga hijau.
3. Muat turun artifact `cvismo-merged-full`.

## Flash

Flash `cvismo-merged-full.bin` pada alamat **0x0**. Contoh:

    esptool.py --chip esp32 write_flash 0x0 cvismo-merged-full.bin

Imej penuh ini memadam tetapan lama.

## Persediaan (sekali sahaja)

1. Sambung ke WiFi `Cvismo Radar XXXX`, kata laluan `cvismo-setup`.
2. Buka `http://192.168.4.1`, isi WiFi rumah dan kata laluan admin.
3. Buka alamat IP `cvismo` (lihat senarai peranti router) dalam pelayar. Siap.

Peranti tambahan (pilihan): buat sama, buka "Peranti tambahan", pilih Nod dan nombor.
Reset kilang: tahan butang BOOT 5 saat.

## Keselamatan

- Dashboard menggunakan HTTP. Gunakan pada rangkaian rumah sahaja; jangan port forward.
- Kata laluan setup bersifat umum. Lakukan persediaan segera selepas flash.
- Kata laluan admin disimpan sebagai hash PBKDF2. Kunci radio nod diterbitkan daripada kata laluan WiFi. Kata laluan WiFi dan kunci radio disimpan dalam flash **tanpa penyulitan**.
- Paket nod disahkan dengan HMAC dan ditolak jika diulang (sehingga gateway dimula semula). Tidak disulitkan.
- Mengesan orang di sebalik dinding melibatkan privasi. Guna dalam ruang anda sendiri dengan pengetahuan penghuni.

## API

Semua selain `status` dan `login` memerlukan sesi; permintaan bukan GET memerlukan header `X-Cvismo`.

`GET /api/status`, `POST /api/setup`, `POST /api/login`, `POST /api/logout`, `GET /api/events`, `GET|POST /api/devices`.

## Pengesahan

Disemak: compile ESP-IDF v5.3.2, imej merged dimuatkan oleh bootloader dalam QEMU sehingga permulaan radio (QEMU tiada WiFi), ujian host pada isyarat sintetik (`sh tests/run.sh`) dan sintaks JavaScript.
Belum disemak: CSI sebenar, radio, dashboard pada peranti, ambang pengesanan di rumah sebenar.

## Changelog

- 0.5.0 (2026-12-27): DIBUANG atas permintaan: pelukis pelan, peta isyarat, latihan postur/pintu/bilangan orang, butang kalibrasi, frasa radio. Peranti lama perlu disediakan semula.
- 0.4.0 (2026-12-27): kalibrasi automatik, pengenalan entiti, paparan tanpa pelan.
- 0.3.0 (2026-12-27): pelan hingga 40x40 dan 3 tingkat, dinding lengkung, tangga, objek baharu, peta isyarat dan ukuran tapak, imbasan peranti, sejarah, penggera.
- 0.2.0 (2026-12-27): paparan 3D WebGL2 dengan bayang dan perabot, dashboard berikon dengan maklumat "i", 10 postur dan 4 tersuai, metrik fizik isyarat. Latihan lama perlu dibuat semula.
- 0.1.1 (2026-12-27): antara muka baharu, nama WiFi persediaan "Cvismo Radar XXXX", wiring diagram.
- 0.1.0 (2026-12-27): keluaran pertama.
