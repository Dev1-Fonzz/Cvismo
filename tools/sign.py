#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Sign and verify Cvismo OTA images (ECDSA P-256 over SHA-256, needs openssl).

  sign.py keygen <private.pem> <public.pem>
  sign.py sign   <private.pem> <image.bin> <signed.bin>
  sign.py verify <public.pem>  <signed.bin>

The signed file is the image followed by 80 bytes:
signature padded to 72, its length (u16 LE), two zero bytes, "CVS1".
"""
import os
import struct
import subprocess
import sys
import tempfile

SIG_MAX, TRAILER, MAGIC = 72, 80, b"CVS1"


def openssl(*args, data=None):
    return subprocess.run(["openssl", *args], input=data, check=True, capture_output=True).stdout


def strip(image):
    return image[:-TRAILER] if len(image) > TRAILER and image.endswith(MAGIC) else image


def keygen(private, public):
    if os.path.exists(private):
        sys.exit(f"{private} already exists; not overwriting a signing key")
    key = openssl("ecparam", "-name", "prime256v1", "-genkey", "-noout")
    with os.fdopen(os.open(private, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as f:
        f.write(key)
    with open(public, "wb") as f:
        f.write(openssl("ec", "-pubout", data=key))


def sign(private, source, target):
    with open(source, "rb") as f:
        image = strip(f.read())
    sig = openssl("dgst", "-sha256", "-sign", private, data=image)
    assert len(sig) <= SIG_MAX
    with open(target, "wb") as f:
        f.write(image + sig.ljust(SIG_MAX, b"\0") + struct.pack("<HH", len(sig), 0) + MAGIC)


def verify(public, source):
    with open(source, "rb") as f:
        data = f.read()
    if len(data) <= TRAILER or not data.endswith(MAGIC):
        sys.exit("not signed")
    tail = data[-TRAILER:]
    length = struct.unpack_from("<H", tail, SIG_MAX)[0]
    with tempfile.NamedTemporaryFile() as sig:
        sig.write(tail[:length])
        sig.flush()
        try:
            openssl("dgst", "-sha256", "-verify", public, "-signature", sig.name, data=data[:-TRAILER])
        except subprocess.CalledProcessError:
            sys.exit("BAD signature")
    print("signature OK")


if __name__ == "__main__":
    commands = {"keygen": (keygen, 2), "sign": (sign, 3), "verify": (verify, 2)}
    entry = commands.get(sys.argv[1] if len(sys.argv) > 1 else "")
    if not entry or len(sys.argv) != 2 + entry[1]:
        sys.exit(__doc__)
    entry[0](*sys.argv[2:])
