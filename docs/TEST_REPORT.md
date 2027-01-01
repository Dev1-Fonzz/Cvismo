# Laporan ujian, Cvismo 1.1.0

Tarikh: 2027-01-01. Dijalankan daripada salinan ZIP yang diekstrak bersih.

**Status: NOT READY** sebagai keluaran stabil. 94/94 semakan automatik lulus, tetapi **tiada satu pun pada perkakasan sebenar**.

Build ESP-IDF v5.3.2 untuk `esp32`: berjaya, tiada amaran daripada kod Cvismo. Imej keluaran dalam QEMU: bootloader memuatkan aplikasi, kemudian panic pada permulaan radio (QEMU tidak meniru WiFi). Sebab itu ujian emulator menggunakan firmware ujian dengan Ethernet tiruan dan komponen pengeluaran yang sama; WiFi, tangkapan CSI dan radio nRF24 tidak dijalankan.

## Host
| Ujian | Dijangka | Sebenar | Keputusan | Persekitaran |
|---|---|---|---|---|
| DSP: logik teras (gerakan, entiti, fasa, lengah, kelajuan) | jawapan diketahui | speed ok | PASS | Host (gcc/Node) |
| Paket radio dan DNS | HMAC, ulangan, jawapan DNS betul | dns ok | PASS | Host (gcc/Node) |
| Rakaman nod 1 | kalibrasi, tiada dakwaan sebelumnya | tests/data/capture-node1.bin ok: 2133 frames, calibrated at 77 s, n... | PASS | Host (gcc/Node) |
| Rakaman nod 2 | kalibrasi, tiada dakwaan sebelumnya | tests/data/capture-node2.bin ok: 1994 frames, calibrated at 77 s, n... | PASS | Host (gcc/Node) |
| Matematik dashboard | FFT, fasa, statistik betul | dashboard maths ok | PASS | Host (gcc/Node) |
| Model bilik dan format rakaman | geometri, pergi balik, CRC | room geometry and recording formats ok | PASS | Host (gcc/Node) |
| Liputan terjemahan | tiada teks tanpa English | ok translation coverage (365 entries) | PASS | Host (gcc/Node) |
| Log masuk, sekatan, sesi | ikut peraturan | login, lockout and session ok | PASS | Host (gcc/Node) |
| Kebenaran dan pengesahan input | 401/403/400 | authorisation and input validation ok | PASS | Host (gcc/Node) |
| Persekitaran dan kedalaman JSON | data tidak sah ditolak | environment storage and JSON depth ok | PASS | Host (gcc/Node) |
| Logout dan tamat sesi | sesi ditolak | logout and session expiry ok | PASS | Host (gcc/Node) |

## Firmware dalam emulator
| Ujian | Dijangka | Sebenar | Keputusan | Persekitaran |
|---|---|---|---|---|
| fresh boot is unprovisioned | provisioned=false | {'provisioned': False, 'authed': False} | PASS | QEMU, firmware ujian |
| asset / | 200 | 200 | PASS | QEMU, firmware ujian |
| asset /style.css | 200 | 200 | PASS | QEMU, firmware ujian |
| asset /i18n.js | 200 | 200 | PASS | QEMU, firmware ujian |
| asset /model.js | 200 | 200 | PASS | QEMU, firmware ujian |
| asset /sandbox.js | 200 | 200 | PASS | QEMU, firmware ujian |
| asset /boot.js | 200 | 200 | PASS | QEMU, firmware ujian |
| setup without CSRF header | 403 | 403 | PASS | QEMU, firmware ujian |
| setup with short password | 400 | 400 | PASS | QEMU, firmware ujian |
| setup accepted | 200 | 200 | PASS | QEMU, firmware ujian |
| provisioning survives restart | provisioned=true | {'provisioned': True, 'authed': False} | PASS | QEMU, firmware ujian |
| second setup refused | 409 | 409 | PASS | QEMU, firmware ujian |
| no session /api/csi?since=0 | 401 | 401 | PASS | QEMU, firmware ujian |
| no session /api/system | 401 | 401 | PASS | QEMU, firmware ujian |
| no session /api/env | 401 | 401 | PASS | QEMU, firmware ujian |
| no session /api/events | 401 | 401 | PASS | QEMU, firmware ujian |
| no session /api/scan | 401 | 401 | PASS | QEMU, firmware ujian |
| no session /api/devices | 401 | 401 | PASS | QEMU, firmware ujian |
| wrong password | 401 | 401 | PASS | QEMU, firmware ujian |
| login | 200 with HttpOnly cookie | (200, True) | PASS | QEMU, firmware ujian |
| silent node is dropped after 5 s | link 0 only | [0] | PASS | QEMU, firmware ujian |
| security headers on the page | CSP and nosniff | default-src 'self'; frame-ancestors 'self' | PASS | QEMU, firmware ujian |
| DSP runs on replayed frames | frames>0, one link | ({'level': 3, 'fps': 19.87343406677246, 'rssi': -55, 'noise': -96, ... | PASS | QEMU, firmware ujian |
| CSI stream format | 256 hex per frame | 128 | PASS | QEMU, firmware ujian |
| CSI cursor does not repeat | seq >= next | 201 | PASS | QEMU, firmware ujian |
| system diagnostics | esp32, tasks, network | ('esp32', '1.1.0-test', [32, 27], [{'name': 'httpd', 'stackFree': 4... | PASS | QEMU, firmware ujian |
| save environment | 200 | 200 | PASS | QEMU, firmware ujian |
| deeply nested JSON refused | 400 and still running | 400 | PASS | QEMU, firmware ujian |
| oversized body refused | 400 | 400 | PASS | QEMU, firmware ujian |
| change without CSRF header | 403 | 403 | PASS | QEMU, firmware ujian |
| OTA refuses junk | 400 | 400 | PASS | QEMU, firmware ujian |
| OTA refuses damaged image | 400 | 400 | PASS | QEMU, firmware ujian |
| running after refused updates | 200 | 200 | PASS | QEMU, firmware ujian |
| OTA accepts valid image | 200 | 200 | PASS | QEMU, firmware ujian |
| boots the new slot | ota_1 | ota_1 | PASS | QEMU, firmware ujian |
| unconfirmed image rolled back after power cut | ota_0 | ota_0 | PASS | QEMU, firmware ujian |
| confirmed image kept after power cut | ota_1 | ota_1 | PASS | QEMU, firmware ujian |
| environment survives power cuts | Ujian | Ujian | PASS | QEMU, firmware ujian |
| lockout after five failures | 429 on sixth | [401, 401, 401, 401, 401, 429] | PASS | QEMU, firmware ujian |
| logout ends session | 401 | 401 | PASS | QEMU, firmware ujian |
| heap stable over 600 requests | loss < 4 KB | 178216 -> 178244, minimum 172380 | PASS | QEMU, firmware ujian |
| no panic in serial log | none | [] | PASS | QEMU, firmware ujian |

## Pelayar
| Ujian | Dijangka | Sebenar | Keputusan | Persekitaran |
|---|---|---|---|---|
| desktop overview fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop live fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop sandbox fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop lab fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop radio fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop recordings fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop devices fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop diagnostics fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop system fits width | lulus | 1280px | PASS | Chromium, API tiruan |
| desktop 3D renders geometry | lulus | 22 colours sampled | PASS | Chromium, API tiruan |
| desktop 3D add object | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| desktop environment saved to device | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| desktop 3D delete object | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| desktop recording stored | lulus | 2 rows | PASS | Chromium, API tiruan |
| recording survives reload | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| replay is labelled | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| JSON export | lulus | 52565 bytes | PASS | Chromium, API tiruan |
| JSON import | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| English switch | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| router loss reported | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| no-data state labelled | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| desktop works without internet | lulus | no outside requests | PASS | Chromium, API tiruan |
| desktop no script errors | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| mobile overview fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile live fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile sandbox fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile lab fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile radio fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile recordings fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile devices fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile diagnostics fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile system fits width | lulus | 360px | PASS | Chromium, API tiruan |
| mobile 3D renders geometry | lulus | 59 colours sampled | PASS | Chromium, API tiruan |
| mobile 3D add object | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| mobile environment saved to device | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| mobile 3D delete object | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| mobile recording stored | lulus | 2 rows | PASS | Chromium, API tiruan |
| mobile works without internet | lulus | no outside requests | PASS | Chromium, API tiruan |
| mobile no script errors | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| WebGL fallback message | lulus | seperti dijangka | PASS | Chromium, API tiruan |
| WebGL fallback editor works | lulus | seperti dijangka | PASS | Chromium, API tiruan |

## Perkakasan
| Ujian | Dijangka | Sebenar | Keputusan | Persekitaran |
|---|---|---|---|---|
| Flash imej penuh dan persediaan | hotspot dan dashboard berfungsi | tidak dijalankan | BELUM DIUJI | Perkakasan |
| But semula selepas persediaan, Tukar WiFi, OTA | hidup semula tanpa panic | tidak dijalankan | BELUM DIUJI | Perkakasan |
| CSI daripada router | bingkai mengalir, sekurang-kurangnya 20/s | tidak dijalankan | BELUM DIUJI | Perkakasan |
| cvismo.local dan alamat IP | kedua-dua membuka dashboard | tidak dijalankan | BELUM DIUJI | Perkakasan |
| Router dimatikan 10 minit | bersambung semula sendiri | tidak dijalankan | BELUM DIUJI | Perkakasan |
| Kata laluan WiFi salah | hotspot pemulihan dengan mesej | tidak dijalankan | BELUM DIUJI | Perkakasan |
| nRF24: nod ke gateway, nod diputuskan | laporan diterima; digugurkan selepas 5 s | tidak dijalankan | BELUM DIUJI | Perkakasan |
| Imbasan spektrum dan peranti | nilai munasabah | tidak dijalankan | BELUM DIUJI | Perkakasan |
| Butang BOOT 5 s | tetapan dipadam | tidak dijalankan | BELUM DIUJI | Perkakasan |
| OTA dan rollback pada flash sebenar | slot bertukar / kembali | tidak dijalankan | BELUM DIUJI | Perkakasan |
| Kawasan kosong 1 jam; berjalan 20 kali | kadar amaran palsu dan pengesanan direkod | tidak dijalankan | BELUM DIUJI | Perkakasan |
| 24 jam berterusan | tiada but semula, heap stabil | tidak dijalankan | BELUM DIUJI | Perkakasan |
| Telefon sebenar (Android, iOS) | paparan dan 3D lancar | tidak dijalankan | BELUM DIUJI | Perkakasan |
| GitHub Actions | ketiga-tiga job hijau | tidak dijalankan | BELUM DIUJI | Perkakasan |

## Ujian dengan data anda sendiri
Rakam `kosong`, `duduk`, `berjalan` (3 minit setiap satu), eksport JSONL, kemudian:

    python3 tools/capture2bin.py rakaman.jsonl rakaman.bin
    gcc -O2 -Icomponents/dsp/include tests/replay.c components/dsp/dsp.c -lm -o replay
    ./replay rakaman.bin
