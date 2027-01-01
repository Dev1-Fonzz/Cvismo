# Had diketahui

1. Belum diuji pada perkakasan: CSI, WiFi, mDNS, pemulihan router, nRF24, butang reset, OTA pada flash sebenar, suhu, kestabilan jangka panjang.
2. **Sahkan but semula pada board.** Dalam QEMU, but semula perisian selepas persediaan pernah panic dalam `esp_timer_init` sebelum kod Cvismo berjalan. But semula tanpa trafik rangkaian tidak panic. Puncanya disyaki peranti emulator yang tidak diset semula, tetapi tidak dibuktikan. Ujian QEMU menggunakan kitaran kuasa sebagai ganti. Pada board, uji but semula selepas persediaan, Tukar WiFi dan OTA.
3. Ketepatan kehadiran, nafas dan jatuh tidak diketahui. Bukan alat keselamatan atau perubatan.
4. Kipas, haiwan, langsir, gangguan WiFi dan perubahan saluran router turut mengubah isyarat.
5. Jarak daripada RSSI boleh tersasar dua kali ganda atau lebih.
6. Nafas dan jatuh pada nod bergantung pada laporan radio 1 Hz.
7. Rakaman hanya berjalan semasa halaman dibuka; main semula tidak mengira semula keputusan peranti.
8. Satu sesi admin pada satu masa. Pelayan HTTP memproses permintaan satu demi satu; klien perlahan boleh melambatkan yang lain.
9. WiFi terbuka dan 5 GHz tidak disokong.
10. Mengubah lukisan bilik tidak mengubah pengesanan.
