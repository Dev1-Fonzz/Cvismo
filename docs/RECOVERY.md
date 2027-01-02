# Pemulihan

| Keadaan | Tindakan |
|---|---|
| WiFi rumah berubah atau router mati | Hotspot `Cvismo Radar` muncul semula. Guna kata laluan peranti, buka 192.168.4.1, Sistem > Tukar WiFi |
| Lupa kata laluan hotspot | Sistem > Akses peranti (jika boleh log masuk). Jika tidak, reset kilang; kata laluan baharu dipaparkan pada port siri |
| Lupa kata laluan admin | Tahan BOOT 5 saat selepas peranti hidup (memadam semua tetapan) |
| Firmware baharu tidak hidup | Tunggu; cabut dan pasang kuasa. Bootloader kembali ke versi lama |
| Peranti tidak bertindak balas langsung | Flash USB (di bawah) |
| Board kosong atau bootloader rosak | Flash USB; OTA memerlukan firmware yang berfungsi |

## Flash USB

    esptool.py --chip esp32 -p <PORT> erase_flash
    esptool.py --chip esp32 -p <PORT> write_flash 0x0 cvismo-merged-full.bin

Jika esptool tidak dapat menyambung: tahan BOOT, tekan EN, lepaskan BOOT. Periksa kabel data, pemacu CP210x/CH340 dan bekalan kuasa (lepaskan nRF24 sementara).

Selepas reset kilang pada **nod**, jana kunci pasangan baharu pada gateway: kiraan paket nod bermula semula dan gateway akan menolaknya sehingga kunci baharu.
