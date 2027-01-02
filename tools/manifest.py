#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Write the release manifest the dashboard reads for online updates.

  manifest.py <signed.bin> <version> <download-url> <notes-file> <out.json>
"""
import hashlib
import json
import sys

if len(sys.argv) != 6:
    sys.exit(__doc__)
image, version, url, notes, out = sys.argv[1:]
if not url.startswith("https://"):
    sys.exit("download URL must use https")
with open(image, "rb") as f:
    data = f.read()
if not data.endswith(b"CVS1"):
    sys.exit("image is not signed")
with open(notes, encoding="utf-8") as f:
    text = f.read().strip()[:2000]
with open(out, "w", encoding="utf-8") as f:
    json.dump({"schema": 1, "project": "cvismo", "chip": "esp32", "version": version, "url": url,
               "size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "notes": text}, f, indent=2)
