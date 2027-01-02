# Laporan ujian, Cvismo 2.0.0

Dijalankan daripada salinan ZIP yang diekstrak bersih.

**Status: NOT READY** sebagai keluaran stabil. Semua semakan automatik lulus (30 kumpulan host, 58 emulator, 5 naik taraf, 70 pelayar), tetapi **tiada satu pun pada perkakasan sebenar**.

Build ESP-IDF v5.3.2 untuk `esp32`: berjaya. Ujian emulator menggunakan firmware ujian (komponen pengeluaran yang sama, Ethernet tiruan, CSI daripada rakaman); WiFi, tangkapan CSI dan nRF24 tidak dijalankan. Ujian pelayar menggunakan API tiruan.

## Host (gcc dengan AddressSanitizer/UBSan, Node, Python)

| Keputusan | Hasil |
|---|---|
| PASS | empty room ok (noise 0.0016) |
| PASS | motion ok |
| PASS | auto calibration ok |
| PASS | entity ok |
| PASS | phase ok |
| PASS | delay spread ok |
| PASS | speed ok |
| PASS | packet ok |
| PASS | dns ok |
| PASS | pairing codes ok |
| PASS | replay protection across reboot and storage failure ok |
| PASS | firmware trailer and version order ok |
| PASS | threshold, spike rejection and scores ok |
| PASS | ok signing and manifest tools |
| PASS | tests/data/capture-node1.bin ok: 2133 frames, calibrated at 77 s, noise 0.111, 19 fps |
| PASS | tests/data/capture-node2.bin ok: 1994 frames, calibrated at 77 s, noise 0.115, 18 fps |
| PASS | pairing codes ok |
| PASS | replay protection across reboot and storage failure ok |
| PASS | firmware trailer and version order ok |
| PASS | threshold, spike rejection and scores ok |
| PASS | ok signing and manifest tools |
| PASS | dashboard maths ok |
| PASS | firmware file checks and simulation model ok |
| PASS | room geometry and recording formats ok |
| PASS | ok translation coverage (501 entries) |
| PASS | login, lockout and session ok |
| PASS | authorisation and input validation ok |
| PASS | environment storage and JSON depth ok |
| PASS | pairing, settings and firmware routes ok |
| PASS | logout and session expiry ok |

## Firmware dalam QEMU (kunci keluaran sebenar)

| Ujian | Dijangka | Sebenar | Keputusan |
|---|---|---|---|
| fresh boot is unprovisioned | provisioned=false | {'provisioned': False, 'authed': False} | PASS |
| asset / | 200 | 200 | PASS |
| asset /style.css | 200 | 200 | PASS |
| asset /i18n.js | 200 | 200 | PASS |
| asset /model.js | 200 | 200 | PASS |
| asset /sandbox.js | 200 | 200 | PASS |
| asset /boot.js | 200 | 200 | PASS |
| setup without CSRF header | 403 | 403 | PASS |
| setup with short password | 400 | 400 | PASS |
| node setup with a wrong pairing code | 400 | 400 | PASS |
| setup accepted | 200 | 200 | PASS |
| provisioning survives restart | provisioned=true | {'provisioned': True, 'authed': False} | PASS |
| second setup refused | 409 | 409 | PASS |
| no session /api/csi?since=0 | 401 | 401 | PASS |
| no session /api/system | 401 | 401 | PASS |
| no session /api/env | 401 | 401 | PASS |
| no session /api/events | 401 | 401 | PASS |
| no session /api/scan | 401 | 401 | PASS |
| no session /api/devices | 401 | 401 | PASS |
| wrong password | 401 | 401 | PASS |
| login | 200 with HttpOnly cookie | (200, True) | PASS |
| silent node is dropped after 5 s | link 0 only | [0] | PASS |
| security headers on the page | CSP and nosniff | default-src 'self'; connect-src 'self' ; frame-ancestors 'self' | PASS |
| DSP runs on replayed frames | frames>0, one link | ({'level': 3, 'fps': 19.94283103942871, 'rssi': -55, 'noise': -96, 'ageMs': 31, 'frames':  | PASS |
| CSI stream format | 256 hex per frame | 128 | PASS |
| CSI cursor does not repeat | seq >= next | 219 | PASS |
| system diagnostics | esp32, tasks, network | ('esp32', '2.0.0-test', [29, 27], [{'name': 'httpd', 'stackFree': 6248}], {'waiting': 0, ' | PASS |
| save environment | 200 | 200 | PASS |
| deeply nested JSON refused | 400 and still running | 400 | PASS |
| oversized body refused | 400 | 400 | PASS |
| change without CSRF header | 403 | 403 | PASS |
| unique hotspot password and pairing code | 10 characters, 34-char code | (10, 33) | PASS |
| firmware identity | signature required | ('2.0.0-test', 'ota_0', True, '65c9ef24f053cacc') | PASS |
| OTA refuses junk | 400 Bukan firmware | (400, 'Bukan firmware Cvismo untuk cip ini (guna fail cvismo-ota)') | PASS |
| OTA refuses an unsigned image | 400 Tandatangan | (400, 'Tandatangan firmware tidak sah atau tiada') | PASS |
| OTA refuses the wrong key | 400 Tandatangan | (400, 'Tandatangan firmware tidak sah atau tiada') | PASS |
| OTA refuses a tampered image | 400  | (400, 'Tandatangan firmware tidak sah atau tiada') | PASS |
| OTA refuses an older version | 400 lebih lama | (400, 'Versi lebih lama. Tandakan benarkan turun versi jika sengaja.') | PASS |
| running after refused and interrupted updates | 200 | 200 | PASS |
| history records refusals | rejected entries with reasons | ['Bukan firmware Cvismo untuk cip ini (guna fail cvismo-ota)', 'Tandatangan firmware tidak | PASS |
| HTTP task stack after signature checks | > 1024 bytes free | 6248 | PASS |
| OTA accepts a signed image | 200 | 200 | PASS |
| boots the new slot | ota_1 | ota_1 | PASS |
| unconfirmed image rolled back after power cut | ota_0 | ota_0 | PASS |
| history records the rollback | rolledback | {'version': '2.0.0-test', 'result': 'rolledback', 'reason': 'Firmware baharu tidak bertaha | PASS |
| OTA accepts the crashing test image | 200 | 200 | PASS |
| new image crashes on first boot | deliberate abort | True | PASS |
| crash on first boot rolls back | ota_0 | ota_0 | PASS |
| rollback is reported | rolledback and invalid version | ('rolledback', '2.0.0-test') | PASS |
| confirmed image kept after power cut | ota_1 | ota_1 | PASS |
| history records the confirmation | confirmed | confirmed | PASS |
| new pairing key | 200 | 200 | PASS |
| pairing code changed, channel kept | new code on channel 40 | 40 | PASS |
| environment survives power cuts | Ujian | Ujian | PASS |
| lockout after five failures | 429 on sixth | [401, 401, 401, 401, 401, 429] | PASS |
| logout ends session | 401 | 401 | PASS |
| heap stable over 600 requests | loss < 4 KB | 170464 -> 170492, minimum 164236 | PASS |
| no panic in serial log | none | [] | PASS |

## Naik taraf 1.1.0 ke 2.0.0 (QEMU)

| Keputusan | Ujian |
|---|---|
| PASS | 1.1.0 installs the signed 2.0 file: 200 |
| PASS | 2.0 keeps the password and settings: ('ota_1', 200, 'RumahLama', 100) |
| PASS | 2.0 creates a random pairing key: 76 |
| PASS | 2.0 keeps the environment: Lama |
| PASS | rollback leaves 1.1.0 set up as before: ('ota_0', 200, 'RumahLama') |

## Pelayar (Chromium, desktop 1280 px dan telefon 360 px)

| Keputusan | Ujian |
|---|---|
| PASS | desktop overview fits width (1280px) |
| PASS | desktop live fits width (1280px) |
| PASS | desktop sandbox fits width (1280px) |
| PASS | desktop lab fits width (1280px) |
| PASS | desktop radio fits width (1280px) |
| PASS | desktop recordings fits width (1280px) |
| PASS | desktop devices fits width (1280px) |
| PASS | desktop diagnostics fits width (1280px) |
| PASS | desktop firmware fits width (1280px) |
| PASS | desktop system fits width (1280px) |
| PASS | desktop 3D renders geometry (27 colours sampled) |
| PASS | desktop 3D add object |
| PASS | desktop environment saved to device |
| PASS | desktop 3D delete object |
| PASS | desktop simulation is labelled |
| PASS | desktop rotate and scale |
| PASS | desktop experiment created |
| PASS | desktop recording stored (2 rows) |
| PASS | desktop session joins active experiment |
| PASS | desktop storage usage shown |
| PASS | desktop session details saved (NamaLabelEksperimenPersekitaranBingkaiHilangTindakanujianko |
| PASS | recording survives reload |
| PASS | replay is labelled |
| PASS | JSON export (55094 bytes) |
| PASS | JSON import |
| PASS | dataset backup ({"e":1,"s":[["ujian","nota ujian",1798869020355,"kosong"],["ujian","nota u |
| PASS | dataset restore (1 sesi dipulihkan, 1 dilangkau) |
| PASS | bad dataset refused |
| PASS | firmware identity and history |
| PASS | foreign file refused |
| PASS | unsigned file refused (Tandatangan firmware tidak sah atau tiada) |
| PASS | downgrade needs the tick box |
| PASS | signed file uploaded with CSRF header (Peranti kembali. Log masuk semula dan semak sejarah |
| PASS | online release found |
| PASS | wrong SHA-256 never uploaded |
| PASS | verified release uploaded |
| PASS | pairing code hidden until asked |
| PASS | pairing code shown |
| PASS | intelligence panel |
| PASS | threshold saved |
| PASS | English switch |
| PASS | router loss reported |
| PASS | no-data state labelled |
| PASS | desktop works without internet (no outside requests) |
| PASS | desktop no script errors |
| PASS | mobile overview fits width (360px) |
| PASS | mobile live fits width (360px) |
| PASS | mobile sandbox fits width (360px) |
| PASS | mobile lab fits width (360px) |
| PASS | mobile radio fits width (360px) |
| PASS | mobile recordings fits width (360px) |
| PASS | mobile devices fits width (360px) |
| PASS | mobile diagnostics fits width (360px) |
| PASS | mobile firmware fits width (360px) |
| PASS | mobile system fits width (360px) |
| PASS | mobile 3D renders geometry (64 colours sampled) |
| PASS | mobile 3D add object |
| PASS | mobile environment saved to device |
| PASS | mobile 3D delete object |
| PASS | mobile simulation is labelled |
| PASS | mobile rotate and scale |
| PASS | mobile experiment created |
| PASS | mobile recording stored (2 rows) |
| PASS | mobile session joins active experiment |
| PASS | mobile storage usage shown |
| PASS | mobile session details saved (NamaLabelEksperimenPersekitaranBingkaiHilangTindakanujiankos |
| PASS | mobile works without internet (no outside requests) |
| PASS | mobile no script errors |
| PASS | WebGL fallback message |
| PASS | WebGL fallback editor works |

## Tidak dijalankan

| Ujian | Sebab |
|---|---|
| Flash, persediaan dengan kata laluan siri, CSI, cvismo.local | tiada board |
| But semula selepas persediaan, Tukar WiFi, OTA pada flash sebenar, rollback | tiada board |
| nRF24: pasangan, laporan nod, saluran, perlindungan ulangan di udara | tiada board/radio |
| Kadar amaran palsu dan pengesanan (kosong 1 jam, berjalan 20 kali) | perlu perkakasan |
| 24 jam berterusan | perlu perkakasan |
| Telefon sebenar Android dan iOS | tiada peranti |
| GitHub Actions dan keluaran manifest | belum pernah dijalankan |
| cppcheck | tidak tersedia; gcc -fanalyzer digunakan pada kod mudah alih |

## Ujian dengan data anda sendiri

Rakam `kosong`, `duduk`, `berjalan`, eksport JSONL, kemudian:

    python3 tools/capture2bin.py rakaman.jsonl rakaman.bin
    gcc -O2 -Icomponents/dsp/include tests/replay.c components/dsp/dsp.c -lm -o replay
    ./replay rakaman.bin
