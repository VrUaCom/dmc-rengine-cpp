"""How every bone of the Ada body becomes the same bone of the male body: python3 make_mould.py   ->   male.mould

skeleton.json holds one scanned skeleton twice, placed in both bodies, so every vertex of a bone has its twin.
For each bone: an affine map, and a cubic correction inside its box for what was bent. Little endian:
"LSW1", number of bones, dz f (mm the other body is moved, so that the axes of both chests meet); for each bone:
name 8s, middle 3f, half box 3f, rows of the map 9f, move 3f, 20 x 3f of the correction. CRC32 of all before it.
The terms are 1 x y z xx xy xz yy yz zz xxx xxy xxz xyy xyz xzz yyy yyz yzz zzz of (p - middle) / 100 mm.

BodyParts3D, (c) The Database Center for Life Science licensed under CC Attribution 4.0 International; see skeleton.LICENSE.md.
"""
import base64, json, pathlib, struct, zlib
import numpy as np

HERE = pathlib.Path(__file__).parent
AWAY = 55.


def terms(q):
    r = range(3)
    return np.stack([np.ones(len(q)), *q.T] + [q[:, i] * q[:, j] for i in r for j in r if j >= i]
                    + [q[:, i] * q[:, j] * q[:, k] for i in r for j in r for k in r if k >= j >= i], 1)


d = json.load(open(HERE / '../asg/skeleton.json'))
ada, male = (np.frombuffer(base64.b64decode(d[s]), '<i2').reshape(-1, 3) * d['unit'] for s in ('ada', 'male'))
out, at, worst = b'LSW1' + struct.pack('<If', len(d['bones']), AWAY), 0, []
for b in d['bones']:
    p, to = ada[at:at + b['n']], male[at:at + b['n']] + [0, 0, AWAY]; at += b['n']
    middle, half = (p.min(0) + p.max(0)) / 2, np.ptp(p, axis=0) / 2
    m = np.linalg.lstsq(np.c_[p, np.ones(len(p))], to, rcond=None)[0]
    left = to - np.c_[p, np.ones(len(p))] @ m; bend = np.zeros((20, 3))
    if abs(left).max() > .25 and len(p) > 80:
        x = terms((p - middle) / 100); bend = np.linalg.lstsq(np.r_[x, .02 * np.eye(20)], np.r_[left, np.zeros((20, 3))], rcond=None)[0]; left = left - x @ bend
    worst.append((round(float(abs(left).max()), 2), b['id']))
    out += struct.pack('<8s78f', b['id'].encode(), *middle, *half, *m[:3].T.ravel(), *m[3], *bend.ravel())
(HERE / 'male.mould').write_bytes(out + struct.pack('<I', zlib.crc32(out)))
print(len(d['bones']), 'bones,', len(out) + 4, 'bytes; furthest off, mm:', sorted(worst)[::-1][:6])
