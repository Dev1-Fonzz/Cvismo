#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Fail if a private key or a common access token is anywhere in the tree."""
import pathlib
import re
import sys

ROOT = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1])
PATTERNS = [re.compile(p) for p in (
    rb'-----BEGIN [A-Z ]*PRIVATE KEY-----\s+[A-Za-z0-9+/=]{40}', rb'gh[pousr]_[A-Za-z0-9]{36}', rb'AKIA[0-9A-Z]{16}')]
found = []
for path in ROOT.rglob('*'):
    if not path.is_file() or {'.git', 'build', 'build-crash'} & set(path.relative_to(ROOT).parts):
        continue
    data = path.read_bytes()
    if any(p.search(data) for p in PATTERNS):
        found.append(str(path.relative_to(ROOT)))
if found:
    sys.exit('possible secret in: ' + ', '.join(found))
print('ok no private keys or access tokens found')
