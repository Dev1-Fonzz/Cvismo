# Manual pengguna

## Keperluan
ESP32-WROOM-32 (4 MB), kabel USB data, router WiFi 2.4 GHz, telefon atau PC dengan pelayar moden. Internet tidak diperlukan.

## Pemasangan
1. Flash `cvismo-merged-full.bin` pada alamat 0x0 (esptool atau alat flash web ESP). Ini memadam tetapan lama.
2. Buka monitor siri (115200) dan catat kata laluan hotspot (dipaparkan setiap 10 saat sebelum persediaan). Sambung ke WiFi `Cvismo Radar XXXX` dengannya, buka `http://192.168.4.1`.
3. Tekan nama WiFi rumah dalam senarai, masukkan kata laluannya, cipta kata laluan admin (minimum 8 aksara). Lakukan segera selepas flash.
4. Sambung semula ke WiFi rumah, buka `http://cvismo.local`. Jika gagal, cari alamat IP peranti `cvismo` dalam halaman router.
5. Letakkan ESP32 3 hingga 6 meter daripada router. Kosongkan kawasan kira-kira satu minit.

Nod tambahan (pilihan, 1 hingga 6): flash sama, dalam persediaan buka "Peranti tambahan", pilih Nod, nombor, dan masukkan **kod pasangan** daripada gateway (Makmal Radio > Tunjuk kod pasangan). Nod dan gateway perlu nRF24L01+ dan WiFi yang sama.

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
| Firmware | Versi, muat naik bertandatangan, kemas kini dalam talian, sejarah, nod |
| Sistem | Tukar WiFi, sandaran, akses peranti, log keluar |

Butang `i` pada setiap panel menerangkan maksud dan had panel itu.

## Label data
- **LANGSUNG**: daripada peranti sekarang. **DIRAKAM**: main semula. **TIADA DATA**: jangan baca graf sebagai keadaan semasa.
- **diukur**, **anggaran** (ralat besar), **geometri pengguna** (lukisan anda). Zon Fresnel ialah model. **simulasi**: hanya dalam mod Simulasi 3D, dikira daripada lukisan; tidak pernah dicampur dengan ukuran.

## Sandbox 3D
Tiga mod: Persekitaran (data sebenar), Simulasi (anggaran RSSI pada lantai mengikut jarak dan halangan; kehilangan setiap halangan diandaikan dan pantulan diabaikan), Permukaan CSI. Butang Putar dan Besarkan/Kecilkan mengubah objek dipilih. Seret untuk putar, dua jari untuk alih pandangan, cubit untuk zum. Tambah dinding dan objek, ubah nombor atau guna **Alih objek**. **Simpan ke peranti** berkongsi lukisan dengan telefon lain. Paparan lanjutan: mod ringan dan tapisan lapisan.

## Rakaman
Isi nama dan label keadaan, tekan Mula rakam. Biarkan halaman terbuka. Maksimum 30000 bingkai. Eksport fail untuk simpanan kekal: pelayar boleh memadam storannya.

## Eksperimen
Rakaman > Eksperimen: beri nama dan catatan, tekan Cipta baharu. Sesi baharu masuk ke eksperimen aktif. Butang Butiran pada sesi mengubah nama, label, catatan dan eksperimen. **Sandarkan semua** menyimpan set data penuh.

## Had pengesanan
Langsung > Kecerdasan isyarat. 100% ialah asal; lebih tinggi bermakna kurang sensitif. Skor dan keyakinan ialah petunjuk, bukan kebarangkalian yang disahkan.

## Sandaran
Sistem > Sandaran: lukisan bilik dan rujukan CSI. Kata laluan tidak disertakan. Selepas pulih, tekan Simpan ke peranti dalam tab 3D.

Masalah: lihat [TROUBLESHOOTING.md](TROUBLESHOOTING.md) dan [RECOVERY.md](RECOVERY.md).

## Privasi
Mengesan kehadiran di sebalik dinding melibatkan privasi. Guna dalam ruang anda sendiri dengan pengetahuan penghuni. Rakaman CSI boleh mendedahkan corak kehadiran.
