# Bina dan flash

## GitHub Actions
1. Muat naik kandungan ZIP ke akar repositori, termasuk `.github` dan `keys`.
2. Tambah secret `CVISMO_SIGNING_KEY` (lihat [OTA.md](OTA.md)).
3. Tab **Actions**, jalankan "Build firmware", muat turun artifact `cvismo-merged-full`.

## Tempatan (ESP-IDF v5.3.2)

    idf.py set-target esp32 build
    sh tools/merge.sh
    python3 tools/sign.py sign <kunci-peribadi.pem> build/cvismo.bin build/cvismo-ota-esp32.bin

Fail dalam `build/`:
- `cvismo-merged-full.bin`: flash pertama melalui USB, alamat 0x0.
- `cvismo-ota-esp32.bin`: kemas kini melalui dashboard (mesti ditandatangani).

## Flash pertama

    esptool.py --chip esp32 -p <PORT> -b 460800 write_flash 0x0 cvismo-merged-full.bin

Ini memadam semua tetapan. Alat flash web ESP juga boleh digunakan. Selepas itu buka monitor siri pada 115200 baud untuk kata laluan hotspot.

## Ujian

    sh tests/run.sh                          # host: DSP, API, pasangan, ulangan, tandatangan, dashboard
    python3 tools/check_secrets.py
    python3 tests/browser/mock.py &          # pelayan tiruan, ujian sahaja
    node tests/browser/run.js                # Playwright + Chromium

Emulator (QEMU Espressif) dengan kunci ujian sementara:

    python3 tools/sign.py keygen /tmp/test.pem /tmp/test.pub
    export CVISMO_OTA_KEY=/tmp/test.pub
    idf.py -C tests/qemu set-target esp32 build
    CVISMO_QEMU_CRASH=1 idf.py -C tests/qemu -B tests/qemu/build-crash build
    python3 tests/qemu/run.py tests/qemu/build tests/qemu/build-crash /tmp/test.pem

`tests/qemu/upgrade.py` menguji naik taraf daripada binaan ujian 1.1.0.
