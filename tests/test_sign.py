"""Signing and manifest tools: a signature verifies, and any change breaks it."""
import hashlib, json, pathlib, subprocess, sys, tempfile

TOOLS = pathlib.Path(__file__).resolve().parents[1] / 'tools'


def run(tool, *args, ok=True):
    done = subprocess.run([sys.executable, str(TOOLS / tool), *map(str, args)], capture_output=True)
    assert (done.returncode == 0) == ok, (tool, args, done.stdout, done.stderr)


with tempfile.TemporaryDirectory() as tmp:
    d = pathlib.Path(tmp)
    image = bytes(range(256)) * 40
    (d / 'app.bin').write_bytes(image)
    run('sign.py', 'keygen', d / 'a.pem', d / 'a.pub')
    run('sign.py', 'keygen', d / 'b.pem', d / 'b.pub')
    run('sign.py', 'keygen', d / 'a.pem', d / 'a.pub', ok=False)        # never overwrites a key
    assert (d / 'a.pem').stat().st_mode & 0o077 == 0
    run('sign.py', 'sign', d / 'a.pem', d / 'app.bin', d / 'signed.bin')
    signed = (d / 'signed.bin').read_bytes()
    assert signed[:-80] == image and signed[-4:] == b'CVS1'
    run('sign.py', 'verify', d / 'a.pub', d / 'signed.bin')
    run('sign.py', 'verify', d / 'b.pub', d / 'signed.bin', ok=False)   # wrong key
    run('sign.py', 'verify', d / 'a.pub', d / 'app.bin', ok=False)      # unsigned
    changed = bytearray(signed)
    changed[100] ^= 1
    (d / 'bad.bin').write_bytes(changed)
    run('sign.py', 'verify', d / 'a.pub', d / 'bad.bin', ok=False)      # tampered
    run('sign.py', 'sign', d / 'b.pem', d / 'signed.bin', d / 'again.bin')
    assert len((d / 'again.bin').read_bytes()) == len(signed)            # re-signing replaces

    (d / 'notes.txt').write_text('Nota keluaran')
    run('manifest.py', d / 'signed.bin', '2.0.0', 'https://example.org/f.bin', d / 'notes.txt', d / 'm.json')
    m = json.loads((d / 'm.json').read_text())
    assert m['sha256'] == hashlib.sha256(signed).hexdigest() and m['size'] == len(signed) and m['chip'] == 'esp32'
    run('manifest.py', d / 'app.bin', '2.0.0', 'https://example.org/f.bin', d / 'notes.txt', d / 'm.json', ok=False)
    run('manifest.py', d / 'signed.bin', '2.0.0', 'http://example.org/f.bin', d / 'notes.txt', d / 'm.json', ok=False)
print('ok signing and manifest tools')
