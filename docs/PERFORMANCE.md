# Laporan prestasi, Cvismo 1.1.0

## Diukur pada build (ESP-IDF v5.3.2, esp32, -Os)
| Perkara | Nilai | Had | Baki |
|---|---|---|---|
| Aplikasi (`cvismo.bin`) | 959,712 B | 1,966,080 B setiap slot | 51% |
| Imej penuh | 1,025,248 B | 4 MB | |
| Bootloader | 26,832 B | 28,672 B | 6% |
| IRAM | 96,686 B | 131,072 B | 26% |
| DRAM statik | 87,928 B | 180,736 B | 51% (untuk heap dan tindanan) |
| Aset dashboard (dalam aplikasi, tanpa mampatan) | 134,374 B | | |

## Dalam emulator (bukan prestasi sebenar)
Firmware ujian tanpa WiFi dan radio: heap bebas kira-kira 172-180 KB, minimum 172 KB; tiada penyusutan selepas 600 permintaan. Pada board, WiFi menggunakan heap tambahan, jadi nilai sebenar akan lebih rendah.

## Belum diukur
Beban CPU, kadar CSI, kependaman, penggunaan kuasa, julat radio, kadar bingkai 3D pada telefon. Selepas flash, tab Diagnostik memaparkan beban CPU, heap, tindanan dan baris gilir; muat turun laporan untuk direkodkan di sini.

## Reka bentuk berkaitan
Ping setiap 20 ms (maks 50 CSI/s); DSP 10 Hz pada teras 1; penimbal tetap 128 bingkai; 3D dan FFT dikira dalam pelayar; 3D dilukis hanya apabila berubah (maks 30 fps); flash ditulis atas arahan pengguna atau garis asas (maks sekali setiap 10 minit) dan kaunter but.
