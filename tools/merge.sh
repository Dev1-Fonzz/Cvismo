#!/bin/sh
# Merge bootloader, partition table and app into one image flashed at offset 0x0.
set -e
cd "$(dirname "$0")/../build"
esptool.py --chip esp32 merge_bin -o cvismo-merged-full.bin \
  --flash_mode dio --flash_freq 40m --flash_size 4MB \
  0x1000 bootloader/bootloader.bin \
  0x8000 partition_table/partition-table.bin \
  0x10000 cvismo.bin
sha256sum cvismo-merged-full.bin > cvismo-merged-full.bin.sha256
# The application alone, for updating from the dashboard.
cp cvismo.bin cvismo-ota-esp32.bin
sha256sum cvismo-ota-esp32.bin > cvismo-ota-esp32.bin.sha256
