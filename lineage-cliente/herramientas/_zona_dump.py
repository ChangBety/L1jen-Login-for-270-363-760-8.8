import struct, sys
from Crypto.Cipher import DES

KEY = b'~!@#%^$<'
GAME = r'D:\workspace\client'

def dec(b):
    return DES.new(KEY, DES.MODE_ECB).decrypt(b)

idx = open(GAME + r'\Text.idx', 'rb').read()
n = struct.unpack_from('<I', idx, 0)[0]
entries = bytearray(idx[4:4 + n * 28])
for i in range(0, len(entries) - 7, 8):
    entries[i:i + 8] = dec(bytes(entries[i:i + 8]))

found = {}
for i in range(n):
    off = i * 28
    o, name, sz = struct.unpack_from('<I20sI', entries, off)
    nm = name.split(b'\x00')[0].decode('ascii', 'replace').lower()
    found[nm] = (o, sz)

pak = open(GAME + r'\Text.pak', 'rb').read()
targets = [t for t in sys.argv[1:]] or ['zone3-e.tbl']
for t in targets:
    if t not in found:
        print('NO EXISTE:', t)
        cands = [k for k in found if t.split('.')[0][:5] in k]
        print('  parecidos:', cands[:20])
        continue
    o, sz = found[t]
    data = bytearray(pak[o:o + sz])
    for i in range(0, len(data) - 7, 8):
        data[i:i + 8] = dec(bytes(data[i:i + 8]))
    try:
        txt = data.decode('cp949')
    except Exception:
        txt = data.decode('latin1')
    print('=== %s (%d bytes) ===' % (t, sz))
    print(txt)
