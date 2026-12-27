"""Turns scanned bones into formulas: python3 fit_bones.py > leg_bones.inc

BodyParts3D, (c) The Database Center for Life Science licensed under CC Attribution 4.0 International.
The numbers written here are adapted from that scan, so the same credit applies to them.

A bone is a curved axis c(t) and a radius r(t, angle). The radius is a cubic B-spline along the
axis and a Fourier series around it. Volume and distance follow from the formula, not from a mesh.
"""
import base64, json, pathlib, sys
import numpy as np

KNOTS, WAVES, CENTRES = 14, 6, 9
d = json.load(open(pathlib.Path(__file__).parent / '../asg/skeleton.json'))
points = np.frombuffer(base64.b64decode(d['ada']), '<i2').reshape(-1, 3) * d['unit']
faces = np.frombuffer(base64.b64decode(d['tri']), '<u2').reshape(-1, 3).astype(int)
wanted = {'femL': 1, 'tibL': 2, 'fibL': 2, 'patL': 4}   # bone -> joint it moves with


def spline(t):
    knots = np.r_[[0] * 3, np.linspace(0, 1, KNOTS - 2), [1] * 3]
    t = np.clip(t, 0, 1 - 1e-9)[:, None]
    b = ((t >= knots[:-1]) & (t < knots[1:])).astype(float)
    for q in range(1, 4):
        l, r = knots[q:-1] - knots[:-q - 1], knots[q + 1:] - knots[1:-q]
        b = (np.where(l > 0, (t - knots[:-q - 1]) / np.where(l > 0, l, 1), 0) * b[:, :-1]
             + np.where(r > 0, (knots[q + 1:] - t) / np.where(r > 0, r, 1), 0) * b[:, 1:])
    return b


def fourier(h):
    return np.stack([np.ones_like(h)] + [g(k * h) for k in range(1, WAVES + 1) for g in (np.cos, np.sin)], 1)


def f(x): return ','.join(f'{v:.3f}f' for v in np.ravel(x))


rng = np.random.default_rng(1)
print('// Made by body/fit_bones.py. Adapted from BodyParts3D, (c) The Database Center for Life Science')
print('// licensed under CC Attribution 4.0 International. See asg/skeleton.LICENSE.md.')
at = face = 0
for b in d['bones']:
    p, t = points[at:at + b['n']], faces[face:face + b['t']]
    at += b['n']; face += b['t']
    if b['id'] not in wanted: continue
    a, u, v = p[t[:, 0]], p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]
    area = np.linalg.norm(np.cross(u, v), axis=1)
    # The head and neck of the thigh bone leave the shaft sideways: one axis cannot describe both.
    parts = [('femL', lambda q: ~((q[:, 0] < 134) & (q[:, 1] > 868))), ('femL neck', lambda q: (q[:, 0] < 140) & (q[:, 1] > 862))] if b['id'] == 'femL' else [(b['id'], None)]
    i = rng.choice(len(t), 30000, p=area / area.sum()); q = rng.random((2, 30000, 1))
    q = np.where(q.sum(0) > 1, 1 - q, q); s = a[i] + q[0] * u[i] + q[1] * v[i]
    true = abs(np.einsum('ij,ij->i', a, np.cross(p[t[:, 1]], p[t[:, 2]])).sum() / 6)
    whole = s
    for name, keep in parts:
        s = whole if keep is None else whole[keep(whole)]
        m = s.mean(0); e = np.linalg.eigh(np.cov((s - m).T))[1][:, ::-1]
        e[:, 2] = np.cross(e[:, 0], e[:, 1]); x = (s - m) @ e
        lo, size = x[:, 0].min(), np.ptp(x[:, 0]); tt = (x[:, 0] - lo) / size
        knots = np.linspace(0, 1, CENTRES)
        c = np.array([(x[abs(tt - k) < .08][:, 1:].max(0) + x[abs(tt - k) < .08][:, 1:].min(0)) / 2 for k in knots])
        y = x[:, 1:] - np.c_[np.interp(tt, knots, c[:, 0]), np.interp(tt, knots, c[:, 1])]
        r, h = np.hypot(*y.T), np.arctan2(y[:, 1], y[:, 0])
        def solve(r_, h_, w_):
            g = (spline(w_)[:, :, None] * fourier(h_)[:, None]).reshape(len(h_), -1)
            return np.linalg.solve(g.T @ g + .05 * np.eye(g.shape[1]), g.T @ r_).reshape(KNOTS, -1)
        k = solve(r, h, tt)
        print(f"{{\"{name}\",{wanted[b['id']]},{{{f(m)}}},{{{f(e.T)}}},{lo:.3f}f,{size:.3f}f,{{{f(c)}}},{{{f(k)}}},{true if name == b['id'] else 0:.0f}.f}},")
