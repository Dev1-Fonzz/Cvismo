# Had diketahui

1. Belum diuji pada perkakasan: CSI, WiFi, mDNS, pemulihan router, nRF24 dan pasangan, butang reset, OTA pada flash sebenar, suhu, kestabilan jangka panjang.
2. **Sahkan but semula pada board.** Dalam QEMU, but semula perisian selepas persediaan pernah panic dalam `esp_timer_init` sebelum kod Cvismo berjalan. Puncanya disyaki emulator tetapi tidak dibuktikan; ujian menggunakan kitaran kuasa sebagai ganti.
3. Bootloader mempunyai kira-kira 6% ruang bebas.
4. Ketepatan kehadiran, nafas dan jatuh tidak diketahui. Bukan alat keselamatan atau perubatan.
5. Kipas, haiwan, langsir, gangguan WiFi dan perubahan saluran router turut mengubah isyarat.
6. Skor kualiti dan keyakinan ialah petunjuk, bukan kebarangkalian.
7. Simulasi 3D ialah model garis lurus dengan kehilangan andaian; tiada pantulan atau belauan.
8. Rakaman, eksperimen dan had 30000 bingkai ada dalam pelayar; tidak disegerakkan antara peranti.
9. Had pengesanan dikenakan pada peranti yang anda buka (gateway atau nod masing-masing).
10. Imbasan WiFi mengganggu CSI seketika. Imbasan nRF24 mengesan tenaga sahaja, bukan penganalisis spektrum.
11. Satu sesi admin; pelayan HTTP memproses permintaan satu demi satu.
12. WiFi terbuka dan 5 GHz tidak disokong. Tiada HTTPS.
13. Nod dikemas kini satu demi satu melalui dashboard masing-masing.
14. Tiada log ralat sistem umum: diagnostik memberi sebab but, kiraan, sejarah firmware dan statistik. Had kadar hanya pada log masuk.
