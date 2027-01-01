# Manual pengguna

## Keperluan
ESP32-WROOM-32 (4 MB), kabel USB data, router WiFi 2.4 GHz, telefon atau PC dengan pelayar moden. Internet tidak diperlukan.

## Pemasangan
1. Flash `cvismo-merged-full.bin` pada alamat 0x0 (esptool atau alat flash web ESP). Ini memadam tetapan lama.
2. Sambung ke WiFi `Cvismo Radar XXXX`, kata laluan `cvismo-setup`. Buka `http://192.168.4.1`.
3. Tekan nama WiFi rumah dalam senarai, masukkan kata laluannya, cipta kata laluan admin (minimum 8 aksara). Lakukan segera selepas flash.
4. Sambung semula ke WiFi rumah, buka `http://cvismo.local`. Jika gagal, cari alamat IP peranti `cvismo` dalam halaman router.
5. Letakkan ESP32 3 hingga 6 meter daripada router. Kosongkan kawasan kira-kira satu minit.

Nod tambahan (pilihan, 1 hingga 6): flash sama, dalam persediaan buka "Peranti tambahan", pilih Nod dan nombor. Nod dan gateway perlu nRF24L01+ dan WiFi yang sama.

## Tab
| Tab | Kegunaan |
|---|---|
| Ringkasan | Keadaan semasa, pautan, kehadiran 24 jam |
| Langsung | Graf gerakan dan RSSI, metrik, kejadian |
| Sandbox 3D | Lukis bilik; lihat pautan di dalamnya, atau permukaan CSI |
| Makmal Isyarat | CSI, frekuensi, perbandingan dengan rujukan |
| Makmal Radio | Spektrum nRF24, saluran, nod, geometri |
| Rakaman | Rakam, main semula, banding, eksport, import |
| Peranti | Peranti lain pada router |
| Diagnostik | Kesihatan, rangkaian, kalibrasi semula, laporan |
| Sistem | OTA, tukar WiFi, sandaran, log keluar |

Butang `i` pada setiap panel menerangkan maksud dan had panel itu.

## Label data
- **LANGSUNG**: daripada peranti sekarang. **DIRAKAM**: main semula. **TIADA DATA**: jangan baca graf sebagai keadaan semasa.
- **diukur**, **anggaran** (ralat besar), **geometri pengguna** (lukisan anda). Zon Fresnel ialah model. Tiada mod simulasi: Cvismo tidak menjana data tiruan.

## Sandbox 3D
Seret untuk putar, dua jari untuk alih pandangan, cubit untuk zum. Tambah dinding dan objek, ubah nombor atau guna **Alih objek**. **Simpan ke peranti** berkongsi lukisan dengan telefon lain. Paparan lanjutan: mod ringan dan tapisan lapisan.

## Rakaman
Isi nama dan label keadaan, tekan Mula rakam. Biarkan halaman terbuka. Maksimum 30000 bingkai. Eksport fail untuk simpanan kekal: pelayar boleh memadam storannya.

## Sandaran
Sistem > Sandaran: lukisan bilik dan rujukan CSI. Kata laluan tidak disertakan. Selepas pulih, tekan Simpan ke peranti dalam tab 3D.

## Penyelesaian masalah
| Masalah | Tindakan |
|---|---|
| `cvismo.local` tidak dibuka | Guna alamat IP; sesetengah telefon atau router menyekat mDNS |
| Hotspot Cvismo muncul semula | Kata laluan atau nama WiFi salah, atau router mati. Buka 192.168.4.1, Sistem > Tukar WiFi |
| TIADA DATA / bingkai 0 | Pastikan router 2.4 GHz dan isyarat cukup; lihat Diagnostik |
| Amaran palsu | Kalibrasi semula dalam kawasan kosong; jauhkan kipas dan langsir |
| Lupa kata laluan admin | Tahan butang BOOT 5 saat (memadam semua tetapan) |
| Kemas kini gagal | Guna `cvismo-ota-esp32.bin`, bukan imej penuh. Firmware lama dikekalkan |

## Privasi
Mengesan kehadiran di sebalik dinding melibatkan privasi. Guna dalam ruang anda sendiri dengan pengetahuan penghuni. Rakaman CSI boleh mendedahkan corak kehadiran.
