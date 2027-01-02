# API HTTP, versi 2

Asas: `http://cvismo.local`. JSON. Ralat: `{"error": "teks"}` dengan status HTTP di bawah. `GET /api/status` melaporkan `api: 2`. Versi 2 hanya menambah laluan dan medan pada versi 1; `POST /api/setup` untuk nod kini memerlukan `pairCode`.

| Status | Maksud |
|---|---|
| 400 | Input tidak sah, atau firmware ditolak (teks menerangkan) |
| 401 | Tiada sesi, atau kata laluan salah |
| 403 | Header `X-Cvismo` tiada |
| 409 | Sudah disediakan |
| 429 | Terlalu banyak cubaan |
| 500 | Gagal menyimpan atau memori |

HTTP biasa: tiada penyulitan semasa penghantaran.

- Sesi: kuki `sid` daripada `/api/login` (HttpOnly, SameSite=Strict, 12 jam, satu sesi aktif, hilang selepas but).
- Semua permintaan yang mengubah sesuatu perlu header `X-Cvismo: 1`.
- 5 kata laluan salah: 429 selama 60 saat.

| Kaedah dan laluan | Sesi | Badan / pertanyaan | Balasan |
|---|---|---|---|
| GET /api/status | tidak* | | `provisioned, authed, wifiError?`; dengan sesi: `role, nodeId, ip, wifi, recovery, ssid, host, calibrating, learned, threshold, api, quality{level,fps,rssi,noise,ageMs,frames,dropped,rejected,outliers,score}, radio, uptime, heap, links[], spectrum[8], physics[9], hours[24]` |
| POST /api/setup | tidak (sekali) | `ssid(1-32), wifiPassword(8-63), adminPassword(8-64), role(0/1), nodeId(0-6), pairCode` (nod sahaja); maks 512 B | `{ok}` kemudian but semula; 409 jika sudah disediakan |
| POST /api/login | tidak | `password`; maks 256 B | `{ok}` + kuki |
| POST /api/logout | ya | | `{ok}` |
| GET /api/scan | selepas persediaan | | `[{ssid,rssi,channel,secure}]` |
| GET /api/csi?since=N | ya | | `{frames:[[seq,ms,rssi,noise,"256 hex"]], next}` (maks 128; bingkai lama terlepas jika lambat) |
| GET /api/system | ya | | `version, chip, cores, revision, cpuMhz, flash, minHeap, reset, bssid?, channel?, spectrum?[126], sweeps?, nodes[], network{gateway,netmask,disconnects,lastReason}, cpu[], tasks[{name,stackFree}], queue{waiting,peak,size}, slot, otaState, radioStatus{ready,channel,sent,failed,refused}, resets{power,software,panic,watchdog,brownout}, store{used,total}, invalidVersion?` |
| GET /api/events | ya | | `{now, events:[[uptime_s,node,type]]}`; type 0 kosong, 1 hadir, 2 jatuh, 3 nod disambung, 4 nod terputus |
| GET /api/env | ya | | objek persekitaran atau `null` |
| POST /api/env | ya | persekitaran; maks 6144 B | `{ok}` |
| GET /api/devices | ya | | `{scanning, devices:[{ip,mac}]}` |
| POST /api/devices | ya | | mula imbasan ARP |
| POST /api/calibrate | ya | | kalibrasi 60 saat |
| POST /api/wifi | ya | `ssid, wifiPassword` | `{ok}` kemudian but semula |
| POST /api/ota | ya | badan = `cvismo-ota-esp32.bin` mentah | `{ok}` kemudian but semula; header pilihan `X-Allow-Downgrade: 1`, `X-Time: <saat epoch>` |
| GET /api/pair | ya | | `{role, paired, channel, apPassword, code?}`; `code` hanya pada gateway |
| POST /api/pair | ya | gateway `{channel: 0-83}` (kunci baharu); nod `{code}` | `{ok}` kemudian but semula |
| POST /api/settings | ya | `{threshold: 70-200}` | `{ok}` |
| GET /api/firmware | ya | | `version, idf, signatureRequired, keyId, manifestUrl, slot, otaState, maxSize, invalidVersion?, history[{version,result,reason,time}]` |
| POST /api/firmware | ya | `{manifestUrl}` (https atau kosong) | `{ok}` |

`result`: pending, confirmed, rejected, rolledback. Rakaman diurus sepenuhnya dalam pelayar; tiada laluan API rakaman.

## Contoh

    curl -c jar -H 'X-Cvismo: 1' -d '{"password":"..."}' http://cvismo.local/api/login
    curl -b jar http://cvismo.local/api/status
    curl -b jar -H 'X-Cvismo: 1' -d '{"threshold":120}' http://cvismo.local/api/settings
    curl -b jar -H 'X-Cvismo: 1' --data-binary @cvismo-ota-esp32.bin http://cvismo.local/api/ota

`links[]`: `id` (0 gateway, 1-6 nod), `anomaly, certainty` (gateway sahaja), `presence, fall, calibrated, activity, entity, motion, noise, bpm, confidence, attenDb, rssi`. Nod yang senyap lebih 5 saat digugurkan.

## Format persekitaran (versi 1)
`{version:1, name, room:{w:1-30,d:1-30,h:1-8}, objects:[maks 32]{id,type,name,node,x,y,z,w,h,d,ry}}`; `type`: router, gateway, node, wall, door, window, furniture, metal, block. Meter dan darjah.

## Format rakaman
JSON `cvismo.session.v1`: `name, label, environment, started, lost, expId, notes, frameCount, iqCrc32, frames:[{seq,ms,rssi,noise,iq}]`. JSONL: satu bingkai sebaris dengan `timestamp, node_id, seq, rssi, noise_floor, label, session, environment, iq_hex`.

Set data `cvismo.dataset.v1`: `{experiments:[{id,name,notes,created}], sessions:[cvismo.session.v1]}`.
