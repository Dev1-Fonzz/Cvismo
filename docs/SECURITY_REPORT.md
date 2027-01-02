# Laporan keselamatan (semakan kendiri, bukan audit bebas)

Model ancaman: rangkaian rumah dipercayai. Jangan port forward. **Dashboard menggunakan HTTP tanpa TLS.**

| Perkara | Keadaan | Baki risiko |
|---|---|---|
| Persediaan | Kata laluan hotspot rawak 10 aksara setiap peranti, dipaparkan pada port siri | Sesiapa dengan akses USB melihatnya |
| Pengesahan | Kata laluan admin, PBKDF2-SHA256 4000 pusingan, salt rawak | Pusingan rendah (had CPU): guna kata laluan panjang |
| Sesi | Token 128-bit, HttpOnly, SameSite=Strict, 12 jam | Dihantar melalui HTTP |
| CSRF | Header `X-Cvismo` + SameSite | |
| Had cubaan | 5 kali, 60 s (global) | Sesiapa pada rangkaian boleh mengunci log masuk seminit |
| Kunci radio | Rawak 128-bit; HMAC dipotong; pasangan dengan kod | Paket tidak disulitkan; kod pasangan dipaparkan melalui HTTP; HMAC pendek dalam paket 32 bait |
| Ulangan | Ditolak, kekal selepas but semula, gagal tertutup jika storan gagal | Reset kilang nod memerlukan kunci baharu |
| OTA | Sesi, CSRF, jenis cip, versi, tandatangan ECDSA P-256, rollback | Akses USB memintas semuanya; tiada anti-rollback eFuse |
| Kemas kini dalam talian | SHA-256 dalam pelayar, tandatangan pada peranti | Halaman HTTP boleh diubah oleh penyerang pada rangkaian; tandatangan pada peranti tetap disemak |
| CSP | `default-src 'self'`; `connect-src` hanya origin manifest yang ditetapkan | |
| Flash | **Tidak disulitkan** | Akses fizikal mendedahkan kata laluan WiFi, kunci radio dan hotspot |
| Input | Had saiz, kedalaman JSON, jenis, julat; alamat manifest ditapis | |
| XSS | Teks dimasukkan sebagai teks; CSV dilindungi daripada formula | |
| Reset kilang | Tahan BOOT 5 s | Akses fizikal |

## Rahsia
Repositori mengandungi kunci **awam** sahaja. `tools/check_secrets.py` berjalan dalam CI. Kunci peribadi hidup di luar projek dan sebagai secret GitHub; putaran kunci: [OTA.md](OTA.md).

## Pilihan pengerasan (tidak dihidupkan)
Secure Boot dan Flash Encryption ESP32 membakar eFuse, tidak boleh diundur dan boleh mematikan board jika tersilap. Hidupkan hanya jika anda faham panduan Espressif; Cvismo tidak menghidupkannya secara automatik dan belum diuji dengannya.
