"""Turns the scanned skeleton into formulas: python3 make_bones.py   ->   ada.bones, male.bones

BodyParts3D, (c) The Database Center for Life Science licensed under CC Attribution 4.0 International.
The numbers written here are adapted from that scan, so the same credit applies to them.

A bone is one smooth function of space: the signed distance to its surface, written as a cubic
B-spline over a small turned box. It holds shape and volume together, may have holes and arches
(pelvis, vertebrae, skull), and gives distance and direction anywhere at the same cost.
Near the surface the function is precise; far away it is squashed: g = d / sqrt(1 + (d/band)^2).

File, little endian: "LSB1", u32 count, then for each bone: id char[8], segment char[8], centre 3f,
axes 9f (rows), corner 3f, cell f, band f, step f, volume f (mm3 of the scan), size 3 x u16, u16 0,
then size[0]*size[1]*size[2] signed bytes; coefficient = byte * step. CRC32 of all before it ends the file.
"""
import base64, json, pathlib, struct, sys, zlib
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from scipy.ndimage import map_coordinates, spline_filter
from scipy.sparse import csr_matrix
from scipy.sparse.linalg import lsqr
from scipy.spatial import cKDTree

HERE = pathlib.Path(__file__).parent
SIZES = (1200, 3000, 7000, 14000, 26000, 45000)   # how many numbers a bone may take
GOOD = .25                                        # mm, mean error that ends the search


def to_triangle(p, a, b, c):
    """Distance from points to triangles, pair by pair."""
    dot = lambda x, y: np.einsum('...i,...i', x, y)
    n = np.cross(b - a, c - a); n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-12
    best, inside = np.full(a.shape[:-1], np.inf), np.ones(a.shape[:-1], bool)
    for u, v in ((a, b), (b, c), (c, a)):
        e, w = v - u, p - u
        t = np.clip(dot(w, e) / (dot(e, e) + 1e-12), 0, 1)[..., None]
        best = np.minimum(best, np.linalg.norm(w - e * t, axis=-1))
        inside &= dot(np.cross(e, w), n) >= 0
    return np.where(inside, abs(dot(p - a, n)), best)


def winding(p, a, b, c):
    out = np.empty(len(p))
    for i in range(0, len(p), 1500):
        x, y, z = (q[None] - p[i:i + 1500, None] for q in (a, b, c))
        l, m, n = (np.sqrt((q * q).sum(-1)) for q in (x, y, z))
        top = (x * np.cross(y, z)).sum(-1)
        out[i:i + 1500] = np.arctan2(top, l * m * n + (x * y).sum(-1) * n + (y * z).sum(-1) * l + (z * x).sum(-1) * m).sum(1)
    return out / (2 * np.pi)


def rows(v, size):
    """The B-spline at points v (in cells) as a sparse matrix over the coefficients."""
    k = np.clip(np.floor(v).astype(int), 1, size - 3); t = v - k
    w = np.stack([(1 - t) ** 3 / 6, 2 / 3 - t ** 2 + t ** 3 / 2, 2 / 3 - (1 - t) ** 2 + (1 - t) ** 3 / 2, t ** 3 / 6], -1)
    weight = np.einsum('ni,nj,nk->nijk', w[:, 0], w[:, 1], w[:, 2]).reshape(len(v), 64)
    a = np.arange(-1, 3); at = lambda x: k[:, x, None] + a
    index = ((at(0)[:, :, None, None] * size[1] + at(1)[:, None, :, None]) * size[2] + at(2)[:, None, None, :]).reshape(len(v), 64)
    return csr_matrix((weight.ravel(), index.ravel(), np.arange(0, 64 * len(v) + 1, 64)), (len(v), int(np.prod(size))))


def fit(job):
    name, seg, p, t = job
    rng = np.random.default_rng(1)
    a, b, c = (p[t[:, k]] for k in range(3))
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    i = rng.choice(len(t), 40000, p=area / area.sum()); q = rng.random((2, 40000, 1)); q = np.where(q.sum(0) > 1, 1 - q, q)
    s = a[i] + q[0] * (b - a)[i] + q[1] * (c - a)[i]
    volume = abs(np.einsum('ij,ij->i', a, np.cross(b, c)).sum() / 6)
    middle = s.mean(0); axes = np.linalg.eigh(np.cov((s - middle).T))[1].T[::-1].copy(); axes[2] = np.cross(axes[0], axes[1])
    place = lambda v: (v - middle) @ axes.T
    s, a, b, c = map(place, (s, a, b, c)); low, high = s.min(0), s.max(0); tree = cKDTree(s)
    # Points just under the surface: a grid alone would step over thin plates and leave holes in them.
    n = np.cross(b - a, c - a)[i]; n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    if np.einsum('ij,ij->i', a, np.cross(b, c)).sum() < 0: n = -n
    deep = (s - .5 * n)[:9000]; near = i[tree.query(deep, 8)[1]]
    under = to_triangle(deep[:, None], a[near], b[near], c[near]).min(1)
    inside = winding(*(np.float32(v) for v in (deep, a, b, c))) > .5
    deep, under = deep[inside & (under > .2)], -under[inside & (under > .2)]
    use = len(deep) * 2 // 3
    for budget in SIZES:
        cell = np.cbrt(np.prod(high - low) / budget)
        for _ in range(12): cell *= np.cbrt(np.prod((high - low) / cell + 6) / budget)
        size = np.ceil((high - low) / cell).astype(int) + 5
        corner = (low + high) / 2 - (size - 1) * cell / 2
        g = (corner + np.stack(np.meshgrid(*map(np.arange, size), indexing='ij'), -1).reshape(-1, 3) * cell)
        near = i[tree.query(g, 6)[1]]
        d = to_triangle(g[:, None], a[near], b[near], c[near]).min(1)
        d = np.where(winding(*(np.float32(v) for v in (g, a, b, c))) > .5, -d, d).reshape(size)
        band = 4 * cell
        k = spline_filter(d / np.sqrt(1 + (d / band) ** 2), 3)
        squash = lambda d: d / np.sqrt(1 + (d / band) ** 2)
        m = rows((np.r_[s[15000:35000], deep[:use]] - corner) / cell, size)
        goal = np.r_[np.zeros(20000), squash(under[:use])]
        k = k + lsqr(m, goal - m @ k.ravel(), damp=.35, iter_lim=25)[0].reshape(size)
        step = abs(k).max() / 127; k = np.round(k / step)
        read = lambda v: map_coordinates(k * step, ((v - corner) / cell).T, order=3, prefilter=False)
        off = abs(read(s[:15000]))
        holes = (read(deep[use:]) > 0).mean() if len(deep) > use + 20 else 0
        best = (name, seg, middle, axes, corner, cell, band, step, volume, size, k.astype(np.int8), off.mean(), holes, np.quantile(off, .99))
        if off.mean() < GOOD and holes < .002: break
    return best


def main():
    d = json.load(open(HERE / '../asg/skeleton.json'))
    faces = np.frombuffer(base64.b64decode(d['tri']), '<u2').reshape(-1, 3).astype(int)
    for sex in sys.argv[1:] or ('ada', 'male'):
        points = np.frombuffer(base64.b64decode(d[sex]), '<i2').reshape(-1, 3) * d['unit']
        jobs, at, face = [], 0, 0
        for b in d['bones']:
            jobs.append((b['id'], b['seg'], points[at:at + b['n']], faces[face:face + b['t']])); at += b['n']; face += b['t']
        with ProcessPoolExecutor() as pool: bones = list(pool.map(fit, jobs, chunksize=4))
        out = b'LSB1' + struct.pack('<I', len(bones))
        for name, seg, middle, axes, corner, cell, band, step, volume, size, k, *_ in bones:
            out += struct.pack('<8s8s19f4H', name.encode(), seg.encode(), *middle, *axes.ravel(), *corner, cell, band, step, volume, *size, 0) + k.tobytes()
        (HERE / f'{sex}.bones').write_bytes(out + struct.pack('<I', zlib.crc32(out)))
        e = np.array([b[-3] for b in bones])
        worst = lambda k: [(b[0], round(float(b[k]), 4)) for b in sorted(bones, key=lambda b: -b[k])[:6]]
        print(sex, len(bones), 'bones', len(out), 'bytes, mean error %.3f mm' % e.mean(), '| worst mean', worst(-3), '| 99%', worst(-1), '| holes', worst(-2))


if __name__ == '__main__': main()
