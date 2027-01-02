# Laporan build dan prestasi, Cvismo 2.0.0

## Diukur pada build (ESP-IDF v5.3.2, esp32, -Os)
| Perkara | Nilai | Had | Baki |
|---|---|---|---|
| Aplikasi (`cvismo.bin`) | 1,009,648 B | 1,966,080 B setiap slot | 49% |
| Bootloader | 26,832 B | 28,672 B | 6% |
| IRAM | 96,686 B | 131,072 B | 26% |
| DRAM statik | 92,832 B | 180,736 B | 49% (untuk heap dan tindanan) |

Tiada amaran pengkompil daripada kod Cvismo. Analisis statik: `gcc -fanalyzer` pada fail C mudah alih dan lapisan API tidak memberi amaran; cppcheck tidak tersedia dan kod yang bergantung pada ESP-IDF tidak dianalisis.

## Dalam emulator (bukan prestasi sebenar)
Tindanan tugas HTTP bebas minimum 6 KB daripada 10 KB selepas pengesahan tandatangan. Heap bebas kira-kira 170 KB tanpa WiFi dan radio, tiada penyusutan selepas 600 permintaan. Pada board, WiFi menggunakan heap tambahan.

## Belum diukur
Beban CPU, kadar CSI, kependaman, penggunaan kuasa, julat radio, masa pengesahan tandatangan pada cip sebenar, kadar bingkai 3D pada telefon.
