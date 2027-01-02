"""Test-only mock of the Cvismo HTTP API. Replays frames captured by others (tests/data)."""
import http.server, json, pathlib, random, struct, time
ROOT = pathlib.Path(__file__).resolve().parents[2]
RAW = (ROOT / 'tests/data/capture-node1.bin').read_bytes()
FRAMES = [RAW[i:i + 132] for i in range(0, len(RAW), 132)]
STATE = {'mode': 'ok', 'env': None, 'manifest': '', 'threshold': 100, 'uploads': [], 'posts': []}
VERSION = '2.0.0'
T0 = time.time()

class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **k):
        super().__init__(*a, directory=str(ROOT / 'components/web/www'), **k)

    def log_message(self, *a):
        pass

    def end_headers(self):
        # Same policy the firmware sends, so violations show up in the tests.
        origin = '/'.join(STATE['manifest'].split('/')[:3])
        self.send_header('Content-Security-Policy', "default-src 'self'; connect-src 'self' %s; frame-ancestors 'self'" % origin)
        self.send_header('X-Content-Type-Options', 'nosniff')
        super().end_headers()

    def reply(self, obj):
        body = json.dumps(obj).encode()
        self.send_response(200)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        data = self.rfile.read(int(self.headers.get('Content-Length') or 0))
        if self.path.startswith('/mode/'):
            STATE['mode'] = self.path[6:]
        if self.path == '/api/env':
            STATE['env'] = json.loads(data)
        if self.path == '/api/firmware':
            STATE['manifest'] = json.loads(data)['manifestUrl']
        if self.path == '/api/settings':
            STATE['threshold'] = json.loads(data)['threshold']
        if self.path == '/api/ota':
            STATE['uploads'].append(dict(size=len(data), downgrade=self.headers.get('X-Allow-Downgrade'), csrf=self.headers.get('X-Cvismo')))
        elif self.path.startswith('/api/'):
            STATE['posts'].append([self.path, data.decode()])
        self.reply({'ok': True})

    def do_GET(self):
        path, bad = self.path, STATE['mode'] == 'bad'
        if path == '/api/status':
            return self.reply(dict(
                provisioned=True, authed=True, api=2, threshold=STATE['threshold'], ip='192.168.1.23', wifi=not bad, recovery=bad, ssid='RumahKu', host='cvismo',
                calibrating=0, learned=60, wifiError='Kata laluan WiFi ditolak oleh router.' if bad else None,
                quality=dict(level=0 if bad else 3, fps=0 if bad else 19, rssi=-55, noise=-96, ageMs=-1 if bad else 40,
                             frames=4200, dropped=0, rejected=2, outliers=1, score=0 if bad else 86),
                radio=False, uptime=812, heap=152000,
                links=[] if bad else [dict(id=0, presence=True, fall=False, calibrated=True, activity=2, entity=1, motion=0.11,
                                           noise=0.111, anomaly=0.73, certainty=70, bpm=0, confidence=0, attenDb=1.2, rssi=-55)],
                spectrum=[1, 1.2, 1.1, .9, .8, 1, 1.3, 1.1], physics=[1.2, .06, .8, .09, 42, 8.5, 0, 19, 41],
                hours=[-1] * 14 + [0, 0, 5, 30, 60, 45, 20, 0, 10, 80]))
        if path == '/api/events':
            return self.reply(dict(now=812, events=[[700, 0, 1]]))
        if path == '/api/env':
            return self.reply(STATE['env'])
        if path == '/api/scan':
            return self.reply([dict(ssid=n, rssi=r, channel=c, secure=s) for n, r, c, s in
                               [('RumahKu', -48, 6, True), ('Jiran 2.4G', -77, 11, True), ('FreeWiFi', -80, 11, False)]])
        if path == '/api/system':
            random.seed(1)
            sweep = [max(0, min(100, (70 if 27 <= i <= 47 else 35 if 2 <= i <= 22 else 4) + random.randint(-4, 8)))
                     for i in range(126)]
            return self.reply(dict(
                version=VERSION, radioStatus=dict(ready=True, channel=76, sent=900, failed=2, refused=0),
                resets=dict(power=3, software=2, panic=0, watchdog=0, brownout=0), store=dict(used=120, total=1008), chip='esp32', cores=2, revision=301, cpuMhz=240, flash=4194304, minHeap=131000,
                reset='Dihidupkan', bssid='aa:bb:cc:dd:ee:ff', channel=6, spectrum=sweep, sweeps=900,
                nodes=[dict(id=1, received=812, lost=3, fps=46, retries=0, failed=1, age=1)],
                network=dict(gateway='192.168.1.1', netmask='255.255.255.0', disconnects=1, lastReason=8),
                cpu=[31, 46], tasks=[dict(name=n, stackFree=v) for n, v in [('dsp', 2100), ('httpd', 1800), ('radio', 900)]],
                queue=dict(waiting=0, peak=3, size=16), slot='ota_0', otaState='valid'))
        if path == '/test/state':
            return self.reply(STATE)
        if path == '/api/pair':
            return self.reply(dict(role='gateway', paired=True, channel=76, apPassword='mockpass23',
                                   code='AAAAAA-BBBBBB-CCCCCC-DDDDDD-EEEEE'))
        if path == '/api/firmware':
            return self.reply(dict(version=VERSION, idf='v5.3.2', signatureRequired=True, keyId='0123456789abcdef',
                manifestUrl=STATE['manifest'], slot='ota_0', otaState='valid', maxSize=1966080,
                history=[dict(version='2.0.0', result='confirmed', reason='', time=1800000000),
                         dict(version='1.9.0', result='rejected', reason='Tandatangan firmware tidak sah atau tiada', time=0)]))
        if path == '/api/devices':
            return self.reply(dict(scanning=False, devices=[['192.168.1.5', 'aa:bb:cc:00:11:22']]))
        if path.startswith('/api/csi'):
            since = int(path.split('=')[1])
            end = int((time.time() - T0) * 19) + 200
            since = max(since, end - 64)
            frames = [[i, i * 52, -55, -96, FRAMES[i % len(FRAMES)][4:].hex()] for i in range(since, end)]
            return self.reply(dict(frames=frames, next=end))
        return super().do_GET()

http.server.ThreadingHTTPServer(('127.0.0.1', 8765), Handler).serve_forever()
