# Kemas kini firmware

## Apa yang disemak peranti
1. Sesi admin dan header CSRF.
2. Imej ESP32 bernama `cvismo`.
3. Versi tidak lebih lama (kecuali "Benarkan turun versi").
4. Tandatangan ECDSA P-256 atas SHA-256 seluruh imej, dengan kunci awam `keys/ota_public.pem` yang dibina ke dalam firmware yang sedang berjalan.
5. Integriti imej ESP-IDF, kemudian tulis ke slot lain.

Imej baharu disahkan selepas 30 saat. Jika ia crash atau kuasa terputus sebelum itu, bootloader kembali ke versi lama dan sejarah mencatat "Dipulihkan".

Turun versi yang dibenarkan masih memerlukan tandatangan yang sah. Perlindungan ini bukan anti-rollback eFuse: sesiapa dengan akses USB boleh flash apa-apa.

## Muat naik fail
Firmware > Muat naik fail > pilih `cvismo-ota-esp32.bin` > Pasang.

## Kemas kini dalam talian
Cvismo tidak mempunyai pelayan rasmi. Masukkan alamat manifest daripada repositori yang anda percayai, contohnya selepas keluaran pertama anda:

    https://raw.githubusercontent.com/<pemilik>/<repo>/firmware-releases/manifest.json

Telefon (bukan ESP32) memuat turun, menyemak saiz dan SHA-256, kemudian menghantar ke peranti yang menyemak tandatangan. Pelayan mesti membenarkan CORS. Format:

    {"schema":1,"project":"cvismo","chip":"esp32","version":"2.0.1",
     "url":"https://.../cvismo-ota-2.0.1.bin","size":1000000,"sha256":"<64 hex>","notes":"..."}

## Kunci tandatangan
Kunci peribadi **tidak pernah** berada dalam repositori, ZIP atau peranti.

- Jika anda diberi `cvismo-signing-key.pem` bersama keluaran ini: simpan di tempat selamat, kemudian GitHub > Settings > Secrets and variables > Actions > `CVISMO_SIGNING_KEY`, tampal seluruh kandungan fail.
- Fork atau mula semula: `python3 tools/sign.py keygen private.pem keys/ota_public.pem`, commit kunci awam sahaja.
- Kunci hilang: peranti sedia ada hanya boleh dikemas kini melalui USB.
- Kunci terdedah: jana pasangan baharu, masukkan kunci awam baharu dalam keluaran peralihan **yang ditandatangani dengan kunci lama**, pasang pada semua peranti, kemudian guna kunci baharu. Peranti yang anda syak sudah dipasang firmware asing: flash melalui USB.

## Menerbitkan keluaran
1. Ubah `PROJECT_VER` dalam `CMakeLists.txt` dan tambah bahagian `## x.y.z` dalam `CHANGELOG.md`.
2. Push tag `vx.y.z`. Workflow membina, menandatangani, mengesahkan, mencipta Release dan mengemas kini cawangan `firmware-releases`. Keluaran bertag gagal jika tiada tandatangan.

## Nod
Setiap nod dikemas kini melalui dashboardnya sendiri (`http://cvismo-N.local`). nRF24 tidak membawa firmware.

## Naik taraf daripada 1.1.0
1. Dalam dashboard 1.1.0: Sistem > Kemas kini firmware, pilih `cvismo-ota-esp32.bin` 2.0.0.
2. Kata laluan admin, WiFi dan lukisan dikekalkan (diuji dalam emulator, belum pada board).
3. Baca kata laluan hotspot baharu dalam Sistem > Akses peranti dan simpan.
4. Naik taraf setiap nod, ambil kod pasangan daripada gateway (Makmal Radio), masukkan pada dashboard nod.
