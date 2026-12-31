"""A pretended iPhone for tests/host.cpp, with the 'cryptography' package and plistlib as the second opinion.
usage: phone.py <host program> <work folder>"""
import threading, hashlib, os, plistlib, socket, struct, subprocess, sys, time
from cryptography.hazmat.primitives.asymmetric import x25519, ed25519, padding
from cryptography.hazmat.primitives.asymmetric.utils import Prehashed
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.exceptions import InvalidTag
import re
host, work = sys.argv[1:3]
HOME, KIND = ('127.0.0.1', socket.AF_INET) if os.environ.get('FOUR') else ('::1', socket.AF_INET6)    # FOUR: over IPv4, as through the car's hotspot
raw = lambda k: k.public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
sha = lambda *p: hashlib.sha512(b''.join(p)).digest()
hkdf = lambda key, salt, info: HKDF(hashes.SHA512(), 32, salt.encode(), info.encode()).derive(key)
label = lambda s: b'\0\0\0\0' + s.encode()
N = int(re.search(r'N_HEX\[\] = "(\w+)"', open(os.path.join(os.path.dirname(__file__), '../src/crypto.c')).read()).group(1), 16)
def tlv(*items):
    o = b''
    for t, v in items:
        while True:
            o += bytes([t, min(len(v), 255)]) + v[:255]; last, v = len(v) >= 255, v[255:]
            if not v: break
    return o
def untlv(b):
    o, i, last = {}, 0, None
    while i < len(b):
        t, n = b[i], b[i+1]; v = b[i+2:i+2+n]; i += 2+n
        o[t] = o[t]+v if last == t else v
        last = t if n == 255 else None
    return o
class Line:
    def __init__(s, port):
        s.s = socket.create_connection((HOME, port)); s.s.settimeout(8); s.k = None; s.box = s.plain = b''; s.cseq = 0
    def on(s, write, read): s.k = (ChaCha20Poly1305(write), ChaCha20Poly1305(read)); s.i = s.o = 0
    def send(s, b, pieces=0):
        if s.k:
            o = b''
            for i in range(0, len(b), 0x4000):
                part = b[i:i+0x4000]; h = struct.pack('<H', len(part)); o += h + s.k[0].encrypt(struct.pack('<IQ', 0, s.o), part, h); s.o += 1
            b = o
        for i in range(0, len(b), pieces or len(b)): s.s.sendall(b[i:i+(pieces or len(b))]); pieces and time.sleep(.001)
    def more(s):
        d = s.s.recv(65536)
        if not d: raise EOFError
        if not s.k: s.plain += d; return
        s.box += d
        while len(s.box) >= 2:
            n = struct.unpack('<H', s.box[:2])[0]
            if len(s.box) < 18+n: break
            s.plain += s.k[1].decrypt(struct.pack('<IQ', 0, s.i), s.box[2:18+n], s.box[:2]); s.i += 1; s.box = s.box[18+n:]
    def message(s):
        while b'\r\n\r\n' not in s.plain: s.more()
        h, s.plain = s.plain.split(b'\r\n\r\n', 1); h = h.decode().split('\r\n'); f = dict(x.split(': ', 1) for x in h[1:])
        n = int(f.get('Content-Length', 0))
        while len(s.plain) < n: s.more()
        b, s.plain = s.plain[:n], s.plain[n:]
        return h[0], f, b
    def ask(s, method, path, body=b'', want=200, pieces=0):
        s.cseq += 1
        if isinstance(body, dict): body = plistlib.dumps(body, fmt=plistlib.FMT_BINARY)
        s.send(f'{method} {path} RTSP/1.0\r\nCSeq: {s.cseq}\r\nContent-Length: {len(body)}\r\n\r\n'.encode()+body, pieces)
        h, f, b = s.message()
        assert h.startswith(f'RTSP/1.0 {want} ') and f['CSeq'] == str(s.cseq), (method, path, h)
        return plistlib.loads(b) if f.get('Content-Type', '').endswith('plist') else b
me, my_id = ed25519.Ed25519PrivateKey.generate(), b'5F2B7A10-0000-4000-8000-00000000ABCD'
def pair(l, code='3939', forge=False):
    m2 = untlv(l.ask('POST', '/pair-setup', tlv((6, b'\1'), (0, b'\0')), pieces=7)); assert m2[6] == b'\2'
    a, pad = int.from_bytes(os.urandom(32), 'big'), lambda n: n.to_bytes(384, 'big')
    A, B = pow(5, a, N), int.from_bytes(m2[3], 'big')
    H = lambda *p: int.from_bytes(sha(*p), 'big')
    k, x, u = H(pad(N), pad(5)), H(m2[2], sha(b'Pair-Setup:', code.encode())), H(pad(A), pad(B))
    S = pow((B-k*pow(5, x, N)) % N, a+u*x, N); K = sha(S.to_bytes((S.bit_length()+7)//8, 'big'))
    M = sha(bytes(p ^ q for p, q in zip(sha(pad(N)), sha(b'\5'))), sha(b'Pair-Setup'), m2[2], pad(A), pad(B), K)
    m4 = untlv(l.ask('POST', '/pair-setup', tlv((6, b'\3'), (3, pad(A)), (4, M))))
    if code != '3939': assert m4 == {6: b'\4', 7: b'\2'}; return
    assert m4 == {6: b'\4', 4: sha(pad(A), M, K)}
    key = ChaCha20Poly1305(hkdf(K, 'Pair-Setup-Encrypt-Salt', 'Pair-Setup-Encrypt-Info'))
    sig = me.sign(hkdf(K, 'Pair-Setup-Controller-Sign-Salt', 'Pair-Setup-Controller-Sign-Info')+my_id+raw(me.public_key()))
    if forge: sig = bytes([sig[0] ^ 1])+sig[1:]
    m6 = untlv(l.ask('POST', '/pair-setup', tlv((6, b'\5'), (5, key.encrypt(label('PS-Msg05'), tlv((1, my_id), (3, raw(me.public_key())), (10, sig)), b'')))))
    if forge: assert m6 == {6: b'\6', 7: b'\2'}; return
    assert m6[6] == b'\6'
    s = untlv(key.decrypt(label('PS-Msg06'), m6[5], b''))
    ed25519.Ed25519PublicKey.from_public_bytes(s[3]).verify(s[10], hkdf(K, 'Pair-Setup-Accessory-Sign-Salt', 'Pair-Setup-Accessory-Sign-Info')+s[1]+s[3])
    return s[1], s[3]
def verify(l, car, stranger=False):
    e = x25519.X25519PrivateKey.generate()
    m2 = untlv(l.ask('POST', '/pair-verify', tlv((6, b'\1'), (3, raw(e.public_key()))))); assert m2[6] == b'\2'
    z = e.exchange(x25519.X25519PublicKey.from_public_bytes(m2[3])); key = ChaCha20Poly1305(hkdf(z, 'Pair-Verify-Encrypt-Salt', 'Pair-Verify-Encrypt-Info'))
    s = untlv(key.decrypt(label('PV-Msg02'), m2[5], b'')); assert s[1] == car[0]
    ed25519.Ed25519PublicKey.from_public_bytes(car[1]).verify(s[10], m2[3]+car[0]+raw(e.public_key()))
    who = ed25519.Ed25519PrivateKey.generate() if stranger else me
    m4 = untlv(l.ask('POST', '/pair-verify', tlv((6, b'\3'), (5, key.encrypt(label('PV-Msg03'), tlv((1, my_id), (10, who.sign(raw(e.public_key())+my_id+m2[3]))), b'')))))
    if stranger: assert m4 == {6: b'\4', 7: b'\2'}; return
    assert m4 == {6: b'\4'}
    l.on(hkdf(z, 'Control-Salt', 'Control-Write-Encryption-Key'), hkdf(z, 'Control-Salt', 'Control-Read-Encryption-Key'))
    return z
def auth(l):
    e = x25519.X25519PrivateKey.generate(); mine = raw(e.public_key())
    b = l.ask('POST', '/auth-setup', b'\1'+mine); theirs = b[:32]; n = struct.unpack('>I', b[32:36])[0]
    assert b[36:36+n] == open(work+'/data/cert.p7b', 'rb').read(); m = struct.unpack('>I', b[36+n:40+n])[0]; sig = b[40+n:]; assert m == len(sig) == 128
    z = e.exchange(x25519.X25519PublicKey.from_public_bytes(theirs)); d = lambda s: hashlib.sha1(s+z).digest()[:16]
    sig = Cipher(algorithms.AES(d(b'AES-KEY')), modes.CTR(d(b'AES-IV'))).decryptor().update(sig)
    pub = serialization.load_pem_private_key(open(work+'/data/key.pem', 'rb').read(), None).public_key()
    pub.verify(sig, hashlib.sha1(theirs+mine).digest(), padding.PKCS1v15(), Prehashed(hashes.SHA1()))
def picture(size):
    f = work+f'/{size}.mp4'
    subprocess.check_call(['ffmpeg', '-v', 'error', '-y', '-f', 'lavfi', '-i', f'testsrc=size={size}:rate=10:duration=1', '-pix_fmt', 'yuv420p', '-c:v', 'libx264', '-profile:v', 'high', f])
    b = open(f, 'rb').read(); i = b.index(b'avcC'); box = b[i-4:i-4+struct.unpack('>I', b[i-4:i])[0]]
    p = subprocess.check_output(['ffprobe', '-v', 'error', '-show_entries', 'packet=pos,size', '-of', 'csv=p=0', f]).decode().split()
    return box, [b[int(q):int(q)+int(s)] for s, q in (x.strip(',').split(',') for x in p)]
canvas = 912 if os.environ.get('LIVE_TILE') else 748        # wide enough for the tile's larger picture
def config(height, body=b'', x=0):
    header = bytearray(128)
    struct.pack_into('<IB', header, 0, len(body), 1)
    struct.pack_into('<ff', header, 16, canvas, 808)
    struct.pack_into('<ffff', header, 32, x, 0, 748 if height == 808 else canvas, height)
    return header + body
def stream(port, z, id, size, spoil=False):
    s = socket.create_connection((HOME, port)); key = ChaCha20Poly1305(hkdf(z, f'DataStream-Salt{id}', 'DataStream-Output-Encryption-Key'))
    box, pics = picture(size); head = lambda n, op: struct.pack('<IB', n, op)+os.urandom(123)
    b = head(len(box)-8, 1)+box[8:] if spoil else config(808, box[8:])
    for i, p in enumerate(pics):
        h = head(len(p)+16, 0); c = key.encrypt(struct.pack('<IQ', 0, i), p, h)
        if spoil: b += h+bytes(16)+c[16:]
        b += h+c
        if i == 2: b += head(0, 2)
    for i in range(0, len(b), 1500): s.sendall(b[i:i+1500])
    return s, len(pics)
prog = subprocess.Popen([host, work+'/data', '60'], stdout=subprocess.PIPE, text=True)
try:
    port = 0
    while not port:
        t = prog.stdout.readline(); assert t; port = int(t.split()[1]) if t.startswith('port') else 0
    junk = Line(port); junk.s.sendall(b'\0'*20000)
    try: assert not junk.s.recv(10)
    except ConnectionResetError: pass
    l = Line(port); l.ask('OPTIONS', '*'); l.ask('SETUP', '/1', {}, 470); l.ask('POST', '/auth-setup', b'x', 500)
    assert pair(l, '1234') is None and pair(l, forge=True) is None
    car = pair(l); verify(l, car, stranger=True); l.s.close()
    # A second visit: paired already, everything on one line.
    l = Line(port); info = l.ask('GET', '/info', {'qualifier': ['txtAirPlay']}); auth(l); z = verify(l, car); info2 = l.ask('GET', '/info'); assert info == info2
    d = {x['type']: x for x in info['displays']}
    tile = bool(os.environ.get('LIVE_TILE'))
    for which, live in ((110, tile),):
        screen = d[which]
        assert screen['initialViewArea'] == 0 and screen['adjacentViewAreas'] == ([1] if live else [])
        assert len(screen['viewAreas']) == (2 if live else 1)
        assert all(v['viewAreaTransitionControl'] == live for v in screen['viewAreas'])
    if tile:
        for i, (height, top) in enumerate(((808, 0), (484, 0))):
            area = d[110]['viewAreas'][i]
            assert area['safeArea']['drawUIOutsideSafeArea'] is False      # true takes the round corners away
            for rect, y in ((area, 0), (area['safeArea'], top)):
                assert (rect['originXPixels'], rect['originYPixels'], rect['widthPixels'], rect['heightPixels']) == (0, y, 912 if i else 748, height-y)
    chosen=bool(os.getenv('CHOSEN'))
    if chosen:
        view='maps:/car/instrumentcluster?showCompass=no&showETA=no&showSpeedLimit=user&maneuverLayout=rightAligned'
        assert d[111]['initialURL']==view and (d[111]['widthPixels'],d[111]['heightPixels'])==(800,600)
        assert (d[111]['widthPhysical'],d[111]['heightPhysical'])==(138,104)
    assert list(d)==([110,111] if chosen else [110]) and (d[110]['widthPixels'], d[110]['heightPixels'])==(912 if tile else 748,808) and 'initialURL' not in d[110]
    assert all(x['audioOutputFormats'] == 0x800 for x in info['audioFormats'] if x['type'] == 101)    # of several the phone takes the lowest
    assert info['features'] == 0x6144540380 and info['modes']['appStates'][1]['speechMode'] == -1.0 and len(info['audioFormats']) == 8 and all(x['type'] < 102 and x['audioOutputFormats'] < 0x1000 for x in info['audioFormats']) and len(info['hidDevices'][0]['hidDescriptor']) == 109
    icon = info['oemIcons'][0]; assert info['oemIconVisible'] is True and info['oemIconLabel'] == 'XC90 CarPlay' and icon['imageData'][:4] == b'\x89PNG' and struct.unpack('>II', icon['imageData'][16:24]) == (120, 120) == (icon['widthPixels'], icon['heightPixels'])
    l.ask('SETUP', 'rtsp://x/1', b'nope', 400); l.ask('SETUP', '/1', b'bplist00'+b'\xff'*60, 400)
    t = socket.socket(KIND, socket.SOCK_DGRAM); t.bind((HOME, 0)); t.settimeout(5)
    hud=KIND==socket.AF_INET6
    s = l.ask('SETUP', '/1', {'timingPort': t.getsockname()[1], 'features': ['viewAreas', 'altScreen']+(['iAPChannel'] if hud else []), 'name': 'Private Name', 'keepAliveLowPower': True}, pieces=11)
    assert ('iAPChannel' in s['enabledFeatures'])==hud
    assert ('altScreen' in s['enabledFeatures'])==chosen and s['keepAlivePort']
    q, a = t.recvfrom(99); assert len(q) == 32 and q[1] == 210 and a[1] == s['timingPort']; now = 0xEE00000012345678
    t.sendto(bytes([128, 211, 0, 7])+bytes(4)+q[24:]+struct.pack('>QQ', now, now), a)
    time.sleep(.2); t.sendto(bytes([128, 210, 0, 7])+bytes(20)+b'ABCDEFGH', a)
    while True:
        r = t.recv(99)
        if r[1] == 211: break
    x, y = struct.unpack('>QQ', r[16:]); assert r[8:16] == b'ABCDEFGH' and 0 <= x-now < 1 << 32 and y >= x, (hex(x), hex(now))
    e = Line(s['eventPort']); e.on(hkdf(z, 'Events-Salt', 'Events-Read-Encryption-Key'), hkdf(z, 'Events-Salt', 'Events-Write-Encryption-Key'))
    big = 17293822569102704642
    m = l.ask('SETUP', '/1', {'streams': [{'type': 110, 'streamConnectionID': big}]})['streams'][0]
    l.ask('RECORD', '/1')
    said = []
    if hud:
        from route_phone import setup_route
        setup_route(l,e,Line,z,hkdf,said if chosen else None)
    e.ask('POST', '/command', {'type': 'x'})
    s1, n1 = stream(m['dataPort'], z, big, f'{canvas}x808')
    # While the phone simulates HUD timeouts the receiver can retry the second screen.
    def secondary(msg):
        return chosen and msg.get('params',{}).get('uuid')==d[111]['uuid']
    while sum(not secondary(x) for x in said)<13:
        said.append(plistlib.loads(e.message()[2]))
    if chosen:
        requests=[x for x in said if secondary(x)]
        assert 2<=len(requests)<=8 and all(x['params']['url']==view for x in requests if x['type']=='showUI')
    assert [x for x in said if x['type'] == 'requestUI'] == [{'type':'requestUI','params':{'url':'nowplaying:'}}], said
    assert not any(x['type'] == 'changeModes' for x in said), said
    assert any(x['type']=='showUI' for x in said)==chosen
    at = lambda b: (b[1], b[2] | b[3] << 8, b[4] | b[5] << 8)
    touches = [x['hidReport'] for x in said if x['type'] == 'hidSendReport' and x['uuid'] == '2a2a2a2a' and len(x['hidReport']) == 12]
    # The first finger alone, exactly as before: reports where the second one is not down and at the origin.
    fingers = [at(b) for b in touches if b[6:] == bytes([1, 0, 0, 0, 0, 0])]
    assert fingers[:3] == [(1, 100, 200), (1, 310, 510), (0, 310, 510)] and {'type': 'forceKeyFrame', 'params': {'uuid': d[110]['uuid']}} in said, said
    # Both fingers down at once: the second one carries its own place.
    both = [b for b in touches if b[1] == 1 and b[7] == 1]
    assert both and (both[0][8] | both[0][9] << 8, both[0][10] | both[0][11] << 8) == (600, 400), both
    keys = [x['hidReport'] for x in said if x['type'] == 'hidSendReport' and x['uuid'] == '2a2a2a2c']; assert keys == [b'\3', b'\0', b'\4', b'\0', b'\5', b'\0'], keys
    m = l.ask('SETUP', '/1', {'streams': [{'type': 111, 'streamConnectionID': 7}, {'type': 100, 'audioType': 'media', 'audioFormat': 0x800, 'streamConnectionID': 9}, {'type': 130}]})['streams']
    if chosen:
        assert [x['type'] for x in m]==[111,100]
        s2,n2=stream(m[0]['dataPort'],z,7,'800x600',spoil=True)
    if chosen:      # the address once more with the first picture, then two steps further away, not at once and not together
        steps, begun, again = [], time.time(), False
        def alive():    # a phone that says nothing for five seconds is gone
            while len(steps) < 2: t.sendto(bytes([128, 210, 0, 7])+bytes(20)+b'ABCDEFGH', a_); time.sleep(1)
        a_ = (HOME, s['timingPort']); threading.Thread(target=alive, daemon=True).start()
        while len(steps) < 2:
            x = plistlib.loads(e.message()[2])
            if x['type'] == 'showUI': assert not steps and x['params']['url'] == view; again = True
            if x['type'] == 'changeMapZoomLevel': assert x['params'] == {'uuid': d[111]['uuid'], 'zoomDirection': 1}, x; steps.append(time.time()-begun)
        assert again and steps[0] > 5.5 and steps[1]-steps[0] > .5, steps
        print('OK'); sys.exit()
    # A phone caching the previous display must not start another video stream.
    assert [x['type'] for x in m] == [100] and m[0]['streamConnectionID'] == 9
    if tile:
        uuid = d[110]['uuid']
        scenario = os.getenv('LIVE_TILE')
        def update(index):
            head, headers, body = e.message()
            assert head == 'POST /command RTSP/1.0'
            assert plistlib.loads(body) == {'type': 'updateViewArea', 'params': {
                'uuid': uuid, 'viewAreaIndex': index, 'adjacentViewAreas': [1-index], 'animationDurationMillis': 10}}
            return int(headers['CSeq'])
        def reply(seq=None, status=200):
            cseq = '' if seq is None else f'CSeq: {seq}\r\n'
            e.send(f"RTSP/1.0 {status} Reply\r\n{cseq}\r\n".encode())
        def sync():
            e.ask('POST', '/command', {'type': 'x'})  # the reply was read before the next press
        def request(params):
            l.ask('POST', '/command', {'type': 'requestViewArea', 'params': params})
        # The radio moved to its tile with both streams running and both fingers down.
        for remaining in (1, 0):
            report = plistlib.loads(e.message()[2])
            assert report['type'] == 'hidSendReport' and report['uuid'] == '2a2a2a2a'
            assert report['hidReport'][1] + report['hidReport'][7] == remaining
        first = update(1)                             # radio initiated; no dock press
        reply(900, 400)                               # unrelated and malformed numbers cannot consume a slot
        reply('bad')
        reply(5)                                      # out of order, followed by delayed HID and key frame replies
        for i in range(1, first):
            if i != 5: reply(None, 400 if i == 1 else 200)
        if scenario == 'geometry':
            s1.sendall(config(485))                   # changed rectangle, unchanged coded dimensions
            time.sleep(2.8)
        else:
            reply()                                   # the phone omits CSeq
        sync()
        request({'uuid': 'other', 'viewAreaIndex': 0})
        request({'uuid': uuid})
        request({'uuid': uuid, 'viewAreaIndex': 9})
        request({'uuid': uuid, 'viewAreaIndex': 0})
        reply(update(0))
        sync()
        request({'uuid': uuid, 'viewAreaIndex': 1})
        last = update(1)
        if scenario in ('timeout', 'silent'):
            s1.sendall(config(484, x=float('nan')) + config(484, x=1))
            restore = update(0)                       # one recovery attempt, even if the radio stays small
            reply()                                   # late success belongs to the shrink
            if scenario == 'timeout':
                reply(restore)
            else:
                time.sleep(2.8)                       # no recovery reply either
                s1.sendall(config(808))               # late confirmation resumes full-screen touch
            sync()
        else:
            reply(last, 400)                          # stay on the original layout, no retries
    assert l.ask('POST', '/feedback') == {'streams': [{'type': 100, 'sampleRate': 44100}]}
    # Music: two channels, highest byte first. The third packet is lost, the fifth comes twice.
    def sound(port, id, n, seq, value, count):
        key = ChaCha20Poly1305(hkdf(z, f'DataStream-Salt{id}', 'DataStream-Output-Encryption-Key')); h = struct.pack('>BBHI4s', 128, 96, seq, 1000+n*count, b'ssrc')
        body = struct.pack(f'>{count}h', *[value+i for i in range(count)]); c = struct.pack('<Q', n); u.sendto(h+key.encrypt(bytes(4)+c, body, h[4:])+c, (HOME, port))
    u = socket.socket(KIND, socket.SOCK_DGRAM); u.bind((HOME, 0)); u.settimeout(5)
    for n in (0, 1, 3, 4, 4): sound(m[0]['dataPort'], 9, n, (65534+n) & 65535, -300+1000*n, 704)
    time.sleep(.4); f = l.ask('POST', '/feedback')['streams'][0]
    assert f['streamConnectionID'] == 9 and f['sampleRate'] == 44100 and 1000 <= f['sampleTime'] < 60000 and f['timestamp'] % 2**64 > now, f
    l.ask('TEARDOWN', '/1', {'streams': [{'type': 100}]})
    # A call: one channel, and the microphone back to our port.
    c = l.ask('SETUP', '/1', {'streams': [{'type': 100, 'audioType': 'telephony', 'audioFormat': 0x400, 'streamConnectionID': 77, 'dataPort': u.getsockname()[1]}]})['streams'][0]
    sound(c['dataPort'], 77, 0, 5, 9000, 320); key = ChaCha20Poly1305(hkdf(z, 'DataStream-Salt77', 'DataStream-Input-Encryption-Key'))
    for n in range(2):
        b = u.recv(3000); assert b[0] == 128 and b[1] == 100 and struct.unpack('>HI', b[2:8]) == (n, n*441) and struct.unpack('<Q', b[-8:])[0] == n, b[:12]
        assert struct.unpack('>441h', key.decrypt(bytes(4)+b[-8:], b[12:-8], b[4:12])) == tuple(range(n*441, n*441+441)) and len(b) < 1300
    l.ask('POST', '/command', {'type': 'requestUI'}); l.ask('POST', '/command', {'type': 'requestUI', 'params': {'url': 'x'*3000}})
    l.ask('POST', '/command', {'type': 'disableBluetooth', 'params': {'deviceID': 'AA:BB:CC:DD:EE:FF'}})
    owner = []
    while len(owner) < 7: owner.append(plistlib.loads(e.message()[2]))
    owner = [x['params']['resources'][0] if x['type'] == 'changeModes' else x['params']['hidReport'] if 'params' in x and 'hidReport' in x['params'] else x.get('hidReport') for x in owner if x['type'] != 'forceKeyFrame']
    assert [(x['resourceID'], x['transferType']) for x in owner if isinstance(x, dict)] == [(2, 3), (2, 4), (2, 3), (2, 1), (2, 2)], owner
    assert owner[0]['unborrowConstraint'] == 500 and owner[3]['takeConstraint'] == 500 and owner[3]['borrowConstraint'] == 100 and owner[5:] == [b'\1', b'\0'], owner
    l.ask('POST', '/command', {'type': 'modesChanged', 'params': {'resources': [{'resourceID': 1, 'entity': 1}, {'resourceID': 2, 'entity': 2, 'permanentEntity': 1}]}})
    l.ask('POST', '/command', {'type': 'duckAudio', 'params': {'durationMs': 250, 'volume': -14.5}}); l.ask('POST', '/command', {'type': 'unduckAudio', 'params': {'durationMs': 250}}); l.ask('POST', '/command', {'type': 'duckAudio', 'params': {'durationMs': -3, 'volume': -900}}); l.ask('POST', '/command', {'type': 'duckAudio'})
    l.ask('POST', '/command', {'type': 'modesChanged', 'params': {'long': 'y'*40000}}); l.ask('TEARDOWN', '/1', {'streams': [{'type': 100}]}); assert l.ask('POST', '/feedback') == b''
    l.ask('TEARDOWN', '/1', {}); l.s.close(); time.sleep(.3)
    # Somebody without the key gets nothing and stops nobody.
    b = Line(port); b.ask('GET', '/info'); b.s.close()
finally:
    time.sleep(.2); open(work+'/data/stop', 'w').close(); out = prog.communicate(timeout=20)[0]; print(out)
assert prog.returncode == 0
if hud:
    assert [x for x in out.splitlines() if x.startswith("TEST_GLASS")] == [
        "TEST_GLASS guide 12","TEST_GLASS arrow 12 400","TEST_GLASS clear"],out[-2100:]
    assert 'TEST_HUD 327\n' in out, out[-1600:]  # H01, event accepted, no stream yet
    assert 'TEST_HUD 102598' in out and 'TEST_HUD 8' in out, out[-1400:]
    assert out.rsplit('TEST_HUD ',1)[1].startswith('0')
else: assert 'TEST_HUD ' not in out and 'TEST_GLASS' not in out
for x in ('by -14 dB (1: not said) within 250 ms', 'by -144 dB (1: not said) within 0 ms', 'by 1 dB (1: not said) within 0 ms'): assert x in out, x
if tile:
    assert out.count("dock asks for full") == out.count("dock asks for Home") == 1
    assert 'status 400 CSeq present value 900' in out and 'CSeq invalid' in out
    assert 'status 400 CSeq absent' in out and 'matched 1 via FIFO' in out
    assert '[view] area 0 accepted: 1' in out and 'VideoConfig canvas 912 x 808' in out
    if scenario == 'geometry':
        assert 'area 1 confirmed by VideoConfig' in out and 'area 912 x 485' in out
    else:
        assert f'matched {first} via FIFO' in out and out.count('[view] area 1 accepted: 1') == 1
    if scenario in ('timeout', 'silent'):
        assert 'invalid rectangle' in out and out.count('requesting area 0') == 1
        assert f'expected {restore} head {last} matched {last} via FIFO' in out
        assert out.count('[view] asked for area') == 4
        if scenario == 'silent':
            assert 'full video only, touch paused' in out and 'full area restored by VideoConfig' in out
        else:
            assert out.count('[view] area 0 accepted: 1') == 2
    else:
        assert '[view] area 1 accepted: 0' in out
st = out.rsplit('status ', 1)[1]
assert f'main {n1} {canvas}x808 map 0 0x0 broken 0 audio 6 ended 1' in st and 'paired 1 verified 1 chip 1 session 1 offers 1 live 1 events 1' in st, st
p = struct.unpack('<3520h', open(work+'/data/sound', 'rb').read()[:7040]); music = lambda n: tuple(-300+1000*n+i for i in range(704))
assert p[:1408] == music(0)+music(1) and p[1408:2112] == (0,)*704 and p[2112:3520] == music(3)+music(4) and all(x in out for x in ('borrowed from the phone: 1', 'gets its sound back: 1', 'taken from the phone: 1', 'way 2: 1', 'of the sound: 2, for good 1'))
assert 'Private' not in out and my_id.decode() not in out
for f, want in (('main', f'{canvas},808,{n1}'),):
    n = subprocess.check_output(['ffprobe', '-v', 'error', '-count_frames', '-show_entries', 'stream=nb_read_frames,width,height', '-of', 'csv=p=0', work+f'/data/{f}.h264']).decode().strip()
    assert n == want, (f, n, want)
print('OK')
