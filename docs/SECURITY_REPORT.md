# Laporan keselamatan (semakan kendiri, bukan audit bebas)

Model ancaman: rangkaian rumah dipercayai. Jangan port forward.

| Perkara | Keadaan | Baki risiko |
|---|---|---|
| Pengesahan | Kata laluan admin, PBKDF2-SHA256 4000 pusingan, salt rawak | Pusingan rendah (had CPU ESP32): guna kata laluan panjang |
| Sesi | Token 128-bit, HttpOnly, SameSite=Strict, 12 jam, perbandingan masa tetap | Dihantar melalui HTTP |
| CSRF | Header `X-Cvismo` + SameSite | |
| Sekatan cubaan | 5 kali, 60 s (global) | Sesiapa pada rangkaian boleh mengunci admin seminit |
| Pendedahan HTTP | **Tiada TLS** | Kata laluan, sesi, firmware boleh dibaca atau diubah oleh pihak pada rangkaian |
| Kunci radio | PBKDF2 daripada kata laluan WiFi; paket disahkan HMAC, ulangan ditolak | Ulangan diterima selepas gateway but semula; tiada penyulitan; kata laluan WiFi lemah masih boleh diteka |
| OTA | Perlu sesi; semak cip, nama projek, integriti imej; rollback | **Tidak ditandatangani**: sesiapa dengan kata laluan admin boleh memasang apa-apa firmware bernama cvismo |
| Flash | **Tidak disulitkan** | Akses fizikal mendedahkan kata laluan WiFi |
| Persediaan | Kata laluan hotspot umum; sesiapa berdekatan boleh menyediakan peranti baharu dahulu | Sediakan segera; reset jika dirampas |
| Input | Had saiz, had kedalaman JSON, jenis dan julat disemak | |
| Kehabisan sumber | Had badan, soket dikitar (LRU), penimbal tetap | Tiada had kadar umum |
| Reset kilang | Tahan BOOT 5 s (akses fizikal) | |
| XSS | Teks dimasukkan sebagai teks; CSP `default-src 'self'`; CSV dilindungi daripada formula | |

## Kebolehlaksanaan tandatangan firmware
- ESP-IDF boleh menyemak imej OTA bertandatangan tanpa Secure Boot. Perlu kunci peribadi diurus oleh pemilik repositori dan disimpan sebagai secret CI; pengguna fork perlu kunci sendiri.
- Secure Boot dan Flash Encryption membakar eFuse (tidak boleh diundur) dan boleh mematikan board jika tersilap.

Kedua-duanya tidak dihidupkan. Cvismo tidak mendakwa keaslian firmware atau penyulitan.

## Kebocoran rahsia
Sumber dan binari tidak mengandungi kata laluan atau kunci peribadi. `cvismo-setup` ialah kata laluan persediaan umum yang didokumenkan.
