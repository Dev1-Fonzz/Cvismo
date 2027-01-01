# Arkitektur (dibekukan pada 1.1.0)

    Router 2.4 GHz <- ping 50/s - ESP32 gateway -> HTTP -> pelayar (3D, makmal, rakaman)
                                      ^
                                      | nRF24, 32 bait, HMAC, kira-kira 1 s
                                   ESP32 nod 1..6

| Komponen | Tanggungjawab |
|---|---|
| config | NVS: tetapan, hash, kunci radio, blob (garis asas, persekitaran) |
| net | AP persediaan, STA, pemulihan, mDNS, ping, imbasan |
| csi | Callback CSI, baris gilir 16, tugas DSP pada teras 1 |
| dsp | C mudah alih: 8 jalur, 10 Hz, gerakan, pernafasan, entiti |
| hub | Keadaan dikongsi dengan mutex, penimbal 128 bingkai |
| radio | Pemacu nRF24, paket, imbasan spektrum |
| web | Aset tertanam, pengesahan, API, OTA, persekitaran, diagnostik |

Dashboard (`components/web/www`): `i18n` bahasa; `analysis` matematik isyarat; `charts` pemplot; `model` bilik, geometri, format rakaman; `app` keadaan dan tinjauan; `views` halaman; `sessions` rakaman; `lab` makmal; `sandbox` WebGL; `boot` permulaan. 3D dipisahkan daripada DSP: semua paparan dikira dalam pelayar.

## Aliran isyarat
1. CSI LLTF (128 bait I/Q, bingkai router sahaja) masuk baris gilir; penuh: dibuang dan dikira.
2. Tugas DSP mengira amplitud; dinormalkan, 8 jalur, sampel 10 Hz. Jurang lebih 3 s mengosongkan penimbal.
3. Gerakan = sisihan piawai 2 s, ambang relatif kepada hingar garis asas. Sebelum garis asas, tiada dakwaan.
4. Pernafasan = puncak 0.1-0.5 Hz dengan keyakinan minimum.

## Skema
Partisi: nvs 0x9000, otadata 0xd000, phy 0xf000, ota_0 0x10000, ota_1 0x1F0000 (0x1E0000 setiap satu), store 0x3D0000 (0x20000). Imej baharu disahkan selepas 30 s; jika tidak, bootloader kembali ke yang lama.

## Had fizik
Satu antena dan 20 MHz: tiada maklumat sudut, resolusi jarak bistatik kira-kira 15 m. Bentuk rumah, objek atau kedudukan orang tidak boleh dibina daripadanya.

## Selepas pembekuan
Hanya pembaikan keselamatan, pepijat kritikal dan keserasian. Perubahan API, format atau partisi memerlukan versi major dan migrasi.
