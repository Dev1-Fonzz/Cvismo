# Pendawaian (ESP32 klasik)

Tanpa nod, hanya ESP32 dan kabel USB diperlukan. nRF24L01+ hanya untuk nod dan imbasan spektrum.

![Wiring](wiring.png)

| nRF24L01+PA+LNA | ESP32 |
|---|---|
| VCC | 3.3 V daripada regulator berasingan (modul kosong: bukan 5 V). Papan adapter berregulator: VIN 5 V |
| GND | GND, dikongsi |
| CE | GPIO4 |
| CSN | GPIO5 |
| SCK | GPIO18 |
| MOSI | GPIO23 |
| MISO | GPIO19 |
| IRQ | Tidak disambung |

- Pasang kapasitor 10-100 uF rapat pada VCC dan GND modul. Pasang antena sebelum dihidupkan.
- GPIO5 ialah pin strapping (masa SDIO); pendawaian ini biasa digunakan, tetapi belum disahkan oleh projek ini pada perkakasan.
- GPIO0 ialah butang BOOT (tahan 5 saat: reset kilang).
- Pematuhan had kuasa pancaran (SKMM) ialah tanggungjawab pemasang.
