# Perisian pihak ketiga

Kod Cvismo berlesen MIT (fail `LICENSE`). Firmware yang dibina turut mengandungi komponen ESP-IDF v5.3.2 di bawah lesen masing-masing. Sesiapa yang mengedarkan fail .bin perlu menyertakan notis ini dan folder `LICENSES/`.

| Komponen | Kegunaan | Lesen | Teks |
|---|---|---|---|
| ESP-IDF (Espressif) | Rangka kerja | Apache-2.0 | `LICENSES/Apache-2.0.txt` |
| Pustaka WiFi dan PHY Espressif (binari) | Radio | Apache-2.0 | sama |
| Mbed TLS | Hash, HMAC dan ECDSA | Apache-2.0 (dwi-lesen) | sama |
| FreeRTOS Kernel | Tugas | MIT | `LICENSES/FreeRTOS-MIT.txt` |
| lwIP | TCP/IP | BSD | `LICENSES/lwIP-BSD.txt` |
| cJSON | JSON | MIT | `LICENSES/cJSON-MIT.txt` |
| newlib | Pustaka C | Pelbagai lesen permisif | `LICENSES/newlib.txt` |
| Rakaman CSI (`tests/data`, tidak masuk firmware) | Ujian | MIT | `LICENSES/test-data-RuView-MIT.txt` |

Senarai ini meliputi komponen utama. ESP-IDF mempunyai subkomponen lain dengan notis sendiri dalam sumbernya.

Dashboard tidak menggunakan pustaka, fon atau ikon pihak ketiga.
