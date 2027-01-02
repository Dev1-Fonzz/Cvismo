# Keperluan perkakasan

| Barang | Perlu | Nota |
|---|---|---|
| ESP32-WROOM-32 (ESP32 klasik), flash 4 MB | ya, satu | Gateway. S2, S3, C3 dan C6 tidak disokong |
| Kabel USB data dan bekalan 5 V stabil | ya | Flash pertama dan pemulihan |
| Router WiFi 2.4 GHz dengan WPA2/WPA3 | ya | 5 GHz dan rangkaian terbuka tidak disokong |
| ESP32 tambahan (1 hingga 6) | pilihan | Nod |
| nRF24L01+ (PA/LNA pun boleh) dan kapasitor 10-100 uF pada VCC | pilihan | Satu pada gateway dan setiap nod |
| Telefon atau PC dengan pelayar moden | ya | WebGL untuk 3D |

Pendawaian nRF24: [WIRING.md](WIRING.md). Modul PA/LNA menarik arus puncak tinggi; guna bekalan 3.3 V yang mampu.

Had fizik: satu antena dan lebar jalur 20 MHz. Tiada sudut ketibaan, dan resolusi jarak kira-kira 15 m.
