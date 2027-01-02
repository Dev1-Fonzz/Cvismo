#!/usr/bin/env python3
"""Upgrade from 1.1.0 over the dashboard, including a rollback, in QEMU.
Usage: python3 tests/qemu/upgrade.py <old-1.1.0-test-build> <new-test-build> <private-key>
The old build is tests/qemu built from a 1.1.0 source tree."""
import glob, http.client, json, os, pathlib, shutil, subprocess, sys, tempfile, time

OLD, NEW, KEY = (pathlib.Path(a).resolve() for a in sys.argv[1:4])
SIGN = pathlib.Path(__file__).resolve().parents[2] / 'tools/sign.py'
QEMU = shutil.which('qemu-system-xtensa') or glob.glob(os.path.expanduser(
    os.environ.get('IDF_TOOLS_PATH', '~/.espressif') + '/tools/qemu-xtensa/*/qemu/bin/qemu-system-xtensa'))[0]
WORK = pathlib.Path(tempfile.mkdtemp())
FLASH, LOG, PORT, ADMIN = WORK / 'flash.bin', WORK / 'serial.log', 8792, 'kata-laluan-lama'
failed = 0

def check(name, actual, ok):
    global failed
    print(('PASS ' if ok else 'FAIL ') + f'{name}: {actual}', flush=True)
    failed += not ok

def call(method, path, body=None, cookie=None, raw=None):
    c = http.client.HTTPConnection('127.0.0.1', PORT, timeout=20)
    head = {'X-Cvismo': '1'}
    if cookie: head['Cookie'] = cookie
    c.request(method, path, raw if raw is not None else json.dumps(body) if body is not None else None, head)
    r = c.getresponse()
    out, got = r.read(), r.getheader('Set-Cookie')
    c.close()
    try: out = json.loads(out)
    except ValueError: pass
    return r.status, out, got

def boot():
    start = LOG.stat().st_size if LOG.exists() else 0
    proc = subprocess.Popen([QEMU, '-nographic', '-no-reboot', '-machine', 'esp32', '-drive', f'file={FLASH},if=mtd,format=raw',
                             '-global', 'driver=timer.esp32.timg,property=wdt_disable,value=true',
                             '-nic', f'user,model=open_eth,hostfwd=tcp:127.0.0.1:{PORT}-:80'],
                            stdin=subprocess.DEVNULL, stdout=open(LOG, 'ab'), stderr=subprocess.STDOUT)
    for _ in range(90):
        try:
            if call('GET', '/api/status')[0] == 200:
                time.sleep(1)
                text = LOG.read_bytes()[start:].decode(errors='replace')
                return proc, text.split('QEMU ready slot=')[1].split()[0] if 'QEMU ready slot=' in text else '?'
        except (OSError, http.client.HTTPException): pass
        time.sleep(1)
    raise SystemExit('device did not answer')

def login():
    code, _, cookie = call('POST', '/api/login', {'password': ADMIN})
    return code, cookie.split(';')[0] if cookie else None

subprocess.run([sys.executable, '-m', 'esptool', '--chip', 'esp32', 'merge_bin', '-o', str(FLASH), '--fill-flash-size', '4MB',
                '0x1000', str(OLD / 'bootloader/bootloader.bin'), '0x8000', str(OLD / 'partition_table/partition-table.bin'),
                '0xd000', str(OLD / 'ota_data_initial.bin'), '0x10000', str(OLD / 'cvismo.bin')], check=True, stdout=subprocess.DEVNULL)
subprocess.run([sys.executable, str(SIGN), 'sign', str(KEY), str(NEW / 'cvismo.bin'), str(WORK / 'signed.bin')], check=True)
image = (WORK / 'signed.bin').read_bytes()

proc, _ = boot()
try:
    call('POST', '/api/setup', dict(ssid='RumahLama', wifiPassword='rahsia-wifi-lama', adminPassword=ADMIN, role=0, nodeId=0))
    proc.wait(timeout=60)
    proc, _ = boot()
    code, cookie = login()
    call('POST', '/api/env', {'version': 1, 'name': 'Lama', 'room': {'w': 4, 'd': 5, 'h': 2.7}, 'objects': []}, cookie)
    code = call('POST', '/api/ota', None, cookie, raw=image)[0]
    check('1.1.0 installs the signed 2.0 file', code, code == 200)
    proc.wait(timeout=60)
    proc, slot = boot()
    code, cookie = login()
    s = call('GET', '/api/status', cookie=cookie)[1]
    pair = call('GET', '/api/pair', cookie=cookie)[1]
    check('2.0 keeps the password and settings', (slot, code, s.get('ssid'), s.get('threshold')),
          slot == 'ota_1' and code == 200 and s['ssid'] == 'RumahLama' and s['threshold'] == 100)
    check('2.0 creates a random pairing key', pair.get('channel'), pair.get('paired') is True and len(pair['code']) == 33)
    env = call('GET', '/api/env', cookie=cookie)[1]
    check('2.0 keeps the environment', env and env.get('name'), bool(env) and env['name'] == 'Lama')
    proc.kill(); proc.wait()                        # power cut before confirmation
    proc, slot = boot()
    code, cookie = login()
    s = call('GET', '/api/status', cookie=cookie)[1]
    check('rollback leaves 1.1.0 set up as before', (slot, code, s.get('ssid')), slot == 'ota_0' and code == 200 and s.get('ssid') == 'RumahLama')
finally:
    proc.kill(); proc.wait()
print(f'{failed} failed (emulator, no Wi-Fi or radio)')
sys.exit(1 if failed else 0)
