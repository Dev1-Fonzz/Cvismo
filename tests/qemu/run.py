#!/usr/bin/env python3
"""Boots the test firmware in QEMU and exercises the real HTTP API.
Usage (after `idf.py -C tests/qemu build`): python3 tests/qemu/run.py <build-dir>"""
import glob, http.client, json, os, pathlib, shutil, subprocess, sys, tempfile, time

BUILD = pathlib.Path(sys.argv[1]).resolve()
QEMU = shutil.which('qemu-system-xtensa') or glob.glob(os.path.expanduser(
    os.environ.get('IDF_TOOLS_PATH', '~/.espressif') + '/tools/qemu-xtensa/*/qemu/bin/qemu-system-xtensa'))[0]
WORK = pathlib.Path(tempfile.mkdtemp())
FLASH, LOG = WORK / 'flash.bin', WORK / 'serial.log'
PORT = 8791
failed = 0
results = []

def check(name, expected, actual, ok):
    global failed
    results.append((name, expected, str(actual), 'PASS' if ok else 'FAIL'))
    print(('PASS ' if ok else 'FAIL ') + f'{name}: {actual}', flush=True)
    failed += not ok

subprocess.run([sys.executable, '-m', 'esptool', '--chip', 'esp32', 'merge_bin', '-o', str(FLASH), '--fill-flash-size', '4MB',
                '0x1000', str(BUILD / 'bootloader/bootloader.bin'), '0x8000', str(BUILD / 'partition_table/partition-table.bin'),
                '0xd000', str(BUILD / 'ota_data_initial.bin'), '0x10000', str(BUILD / 'cvismo.bin')],
               check=True, stdout=subprocess.DEVNULL)

def boot():
    start = LOG.stat().st_size if LOG.exists() else 0
    proc = subprocess.Popen([QEMU, '-nographic', '-no-reboot', '-machine', 'esp32', '-drive', f'file={FLASH},if=mtd,format=raw',
                             '-global', 'driver=timer.esp32.timg,property=wdt_disable,value=true',
                             '-nic', f'user,model=open_eth,hostfwd=tcp:127.0.0.1:{PORT}-:80'],
                            stdin=subprocess.DEVNULL, stdout=open(LOG, 'ab'), stderr=subprocess.STDOUT)
    wait_up()
    return proc, start

def stop(proc):
    proc.kill()
    proc.wait()

def restarted(proc):
    """The firmware asked for a restart: -no-reboot makes the emulator exit, and we
    power it on again. QEMU's own soft reset leaves peripherals half-reset."""
    proc.wait(timeout=60)
    return boot()

def call(method, path, body=None, cookie=None, csrf=True, raw=None):
    c = http.client.HTTPConnection('127.0.0.1', PORT, timeout=20)
    head = {}
    if csrf: head['X-Cvismo'] = '1'
    if cookie: head['Cookie'] = cookie
    data = raw if raw is not None else (json.dumps(body) if body is not None else None)
    c.request(method, path, data, head)
    r = c.getresponse()
    out = r.read()
    got = r.getheader('Set-Cookie')
    c.close()
    try: out = json.loads(out)
    except ValueError: pass
    return r.status, out, got

def wait_up(limit=90):
    end = time.time() + limit
    while time.time() < end:
        try:
            if call('GET', '/api/status')[0] == 200: return
        except (OSError, http.client.HTTPException): pass
        time.sleep(1)
    print(LOG.read_text(errors='replace')[-3000:])
    raise SystemExit('device did not answer')

def slot(start):
    text = LOG.read_bytes()[start:].decode(errors='replace')
    return text.split('QEMU ready slot=')[1].split()[0] if 'QEMU ready slot=' in text else '?'

ADMIN = 'kata-laluan-ujian'
setup = dict(ssid='RumahUjian', wifiPassword='rahsia-wifi-ujian', adminPassword=ADMIN, role=0, nodeId=0)
proc, start = boot()
try:
    s = call('GET', '/api/status')[1]
    check('fresh boot is unprovisioned', 'provisioned=false', s, s['provisioned'] is False)
    for path in ('/', '/style.css', '/i18n.js', '/model.js', '/sandbox.js', '/boot.js'):
        code, out, _ = call('GET', path)
        check('asset ' + path, '200', code, code == 200 and len(out) > 100)
    code = call('POST', '/api/setup', setup, csrf=False)[0]
    check('setup without CSRF header', '403', code, code == 403)
    code = call('POST', '/api/setup', dict(setup, adminPassword='x'))[0]
    check('setup with short password', '400', code, code == 400)
    code = call('POST', '/api/setup', setup)[0]
    check('setup accepted', '200', code, code == 200)
    proc, start = restarted(proc)
    s = call('GET', '/api/status')[1]
    check('provisioning survives restart', 'provisioned=true', s, s['provisioned'] is True)
    code = call('POST', '/api/setup', setup)[0]
    check('second setup refused', '409', code, code == 409)
    for path in ('/api/csi?since=0', '/api/system', '/api/env', '/api/events', '/api/scan', '/api/devices'):
        code = call('GET', path)[0]
        check('no session ' + path, '401', code, code == 401)
    code = call('POST', '/api/login', {'password': 'salah-sekali'})[0]
    check('wrong password', '401', code, code == 401)
    code, _, cookie = call('POST', '/api/login', {'password': ADMIN})
    check('login', '200 with HttpOnly cookie', (code, bool(cookie)), code == 200 and 'HttpOnly' in (cookie or ''))
    cookie = cookie.split(';')[0]

    time.sleep(7)
    s = call('GET', '/api/status', cookie=cookie)[1]
    check('silent node is dropped after 5 s', 'link 0 only', [l['id'] for l in s['links']], [l['id'] for l in s['links']] == [0])
    c = http.client.HTTPConnection('127.0.0.1', PORT, timeout=20)
    c.request('GET', '/')
    r = c.getresponse(); r.read()
    check('security headers on the page', 'CSP and nosniff', r.getheader('Content-Security-Policy'),
          "default-src 'self'" in (r.getheader('Content-Security-Policy') or '') and r.getheader('X-Content-Type-Options') == 'nosniff')
    c.close()
    check('DSP runs on replayed frames', 'frames>0, one link', (s['quality'], len(s['links'])), s['quality']['frames'] > 0 and len(s['links']) == 1)
    csi = call('GET', '/api/csi?since=0', cookie=cookie)[1]
    ok = csi['frames'] and all(len(f) == 5 and len(f[4]) == 256 for f in csi['frames'])
    check('CSI stream format', '256 hex per frame', len(csi['frames']), bool(ok))
    again = call('GET', f"/api/csi?since={csi['next']}", cookie=cookie)[1]
    check('CSI cursor does not repeat', 'seq >= next', again['next'], all(f[0] >= csi['next'] for f in again['frames']))
    y = call('GET', '/api/system', cookie=cookie)[1]
    check('system diagnostics', 'esp32, tasks, network', (y['chip'], y['version'], y.get('cpu'), y.get('tasks'), y.get('queue')),
          y['chip'] == 'esp32' and 'network' in y and 'queue' in y)

    env = {'version': 1, 'name': 'Ujian', 'room': {'w': 4, 'd': 5, 'h': 2.7},
           'objects': [{'id': 1, 'type': 'wall', 'name': 'W', 'x': 1, 'y': 0, 'z': 1, 'w': 2, 'h': 2, 'd': 0.2, 'ry': 0, 'node': 0}]}
    code = call('POST', '/api/env', env, cookie)[0]
    check('save environment', '200', code, code == 200)
    code = call('POST', '/api/env', None, cookie, raw='[' * 3000 + ']' * 3000)[0]
    check('deeply nested JSON refused', '400 and still running', code, code == 400 and call('GET', '/api/status')[0] == 200)
    code = call('POST', '/api/env', None, cookie, raw='x' * 9000)[0]
    check('oversized body refused', '400', code, code == 400)
    code = call('POST', '/api/env', env, cookie, csrf=False)[0]
    check('change without CSRF header', '403', code, code == 403)

    code, out, _ = call('POST', '/api/ota', None, cookie, raw=b'not a firmware image' * 40)
    check('OTA refuses junk', '400', code, code == 400)
    image = (BUILD / 'cvismo.bin').read_bytes()
    damaged = bytearray(image); damaged[len(image) // 2] ^= 0xFF
    code, out, _ = call('POST', '/api/ota', None, cookie, raw=bytes(damaged))
    check('OTA refuses damaged image', '400', code, code == 400)
    code = call('GET', '/api/status', cookie=cookie)[0]
    check('running after refused updates', '200', code, code == 200)

    # Good image: lands in the other slot; cutting power before confirmation rolls back.
    code = call('POST', '/api/ota', None, cookie, raw=image)[0]
    check('OTA accepts valid image', '200', code, code == 200)
    proc, start = restarted(proc); time.sleep(1)
    check('boots the new slot', 'ota_1', slot(start), slot(start) == 'ota_1')
    stop(proc)
    proc, start = boot(); time.sleep(1)
    check('unconfirmed image rolled back after power cut', 'ota_0', slot(start), slot(start) == 'ota_0')

    # Same again, but let it confirm itself.
    cookie = call('POST', '/api/login', {'password': ADMIN})[2].split(';')[0]
    call('POST', '/api/ota', None, cookie, raw=image)
    proc, start = restarted(proc); time.sleep(40)
    stop(proc)
    proc, start = boot(); time.sleep(1)
    check('confirmed image kept after power cut', 'ota_1', slot(start), slot(start) == 'ota_1')

    cookie = call('POST', '/api/login', {'password': ADMIN})[2].split(';')[0]
    saved = call('GET', '/api/env', cookie=cookie)[1]
    check('environment survives power cuts', 'Ujian', saved and saved.get('name'), bool(saved) and saved['name'] == 'Ujian')
    codes = [call('POST', '/api/login', {'password': 'tidak-betul'})[0] for _ in range(6)]
    check('lockout after five failures', '429 on sixth', codes, codes[-1] == 429)
    call('POST', '/api/logout', None, cookie)
    code = call('GET', '/api/system', cookie=cookie)[0]
    check('logout ends session', '401', code, code == 401)

    # Endurance: repeated polling must not leak.
    stop(proc)
    proc, start = boot()
    cookie = call('POST', '/api/login', {'password': ADMIN})[2].split(';')[0]
    for _ in range(20): call('GET', '/api/status', cookie=cookie)
    heap0 = call('GET', '/api/status', cookie=cookie)[1]['heap']
    since = 0
    for _ in range(300):
        call('GET', '/api/status', cookie=cookie)
        since = call('GET', f'/api/csi?since={since}', cookie=cookie)[1]['next']
    time.sleep(3)
    heap1 = call('GET', '/api/status', cookie=cookie)[1]['heap']
    y = call('GET', '/api/system', cookie=cookie)[1]
    check('heap stable over 600 requests', 'loss < 4 KB', f'{heap0} -> {heap1}, minimum {y["minHeap"]}', heap0 - heap1 < 4096)
    text = LOG.read_text(errors='replace')
    bad = [w for w in ('Guru Meditation', 'stack overflow', 'CORRUPT HEAP', 'abort()') if w in text]
    check('no panic in serial log', 'none', bad, not bad)
finally:
    stop(proc)
    (BUILD / 'qemu-results.json').write_text(json.dumps(results, indent=1))
    shutil.copy(LOG, BUILD / 'qemu-serial.log')

print(f'{len(results) - failed} passed, {failed} failed (emulator, no Wi-Fi or radio)')
sys.exit(1 if failed else 0)
