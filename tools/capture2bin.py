#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Convert a Cvismo recording (or RuView .csi.jsonl) to the replay format.

usage: capture2bin.py recording.jsonl out.bin [node_id]
"""
import json
import struct
import sys


def main():
    source, target = sys.argv[1], sys.argv[2]
    node = int(sys.argv[3]) if len(sys.argv) > 3 else None
    start = None
    count = 0
    with open(source) as src, open(target, "wb") as out:
        for line in src:
            row = json.loads(line)
            iq = row.get("iq_hex", "")
            if len(iq) != 256 or (node is not None and row.get("node_id") != node):
                continue
            stamp = float(row["timestamp"])
            start = stamp if start is None else start
            out.write(struct.pack("<I", int((stamp - start) * 1000)) + bytes.fromhex(iq))
            count += 1
    print(f"{count} frames")


if __name__ == "__main__":
    main()
