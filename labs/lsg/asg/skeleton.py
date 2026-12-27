"""Fits the scanned BodyParts3D skeleton to both Human DNA bodies and writes skeleton.json.

Optional authoring tool: the page build uses the checked-in skeleton.json.
    pip install numpy scipy trimesh fast-simplification
    python3 skeleton.py <directory with BodyParts3D 4.0 FJ*.obj files>
Take the OBJ files from partof_BP3D_4.0_obj_99.zip and, for the teeth, isa_BP3D_4.0_obj_99.zip at
https://dbarchive.biosciencedbc.jp/en/bodyparts3d/download.html
BodyParts3D, (c) The Database Center for Life Science licensed under CC Attribution 4.0 International.

Bones keep their scanned shape. They are simplified, then placed on the joints of ada.json and
male.json: the trunk by a smooth map, the skull by a similarity, and each limb bone by the frame
between its two joints. Paired bones are stored once (left) and mirrored by the page.
"""
import base64, json, multiprocessing, sys
from pathlib import Path
import numpy as np, trimesh, fast_simplification
from scipy.interpolate import PchipInterpolator
from scipy.optimize import least_squares
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.spatial import cKDTree

HERE, SOURCE = Path(__file__).parent, Path(sys.argv[1])
AX = lambda *a: np.array(a, float)
X, Y, Z = np.eye(3)
unit = lambda v: v / np.linalg.norm(v)

# id, Ukrainian name, source files, triangles, segment, shape, material.
# A name ending in 'L' is stored once and mirrored. shape 'tube' exports a centreline.
B = []
def add(id, name, files, tris, seg, shape='', kind='bone'):
    B.append(dict(id=id, name=name, files=['FJ%d' % f for f in np.atleast_1d(files)], tris=tris, seg=seg, shape=shape, kind=kind))
lumbar, thoracic = [3157, 3159, 3162, 3165, 3168], [3158, 3160, 3163, 3166, 3169, 3171, 3173, 3174, 3175, 3154, 3155, 3156]
cervical = [3176, 3177, 3161, 3164, 3167, 3170, 3172]
for i in range(5): add('sp%d' % (4 - i), 'Поперековий L%d' % (i + 1), lumbar[i], 460, 'trunk', 'vertebra')
for i in range(12): add('sp%d' % (16 - i), 'Грудний T%d' % (i + 1), thoracic[i], 420, 'trunk', 'vertebra')
for i in range(7): add('sp%d' % (23 - i), 'Шийний C%d' % (i + 1), cervical[i], 400, 'trunk', 'vertebra')
for i, f in enumerate([3202, 3213, 3218, 3219, 3220, 3221, 3222, 3223, 3224, 3203, 3204, 3205, 3206, 3207, 3208, 3209, 3210, 3211, 3212, 3214, 3215, 3216, 3217]):
    add('disc%d' % i, 'Міжхребцевий диск %d' % (i + 1), f, 70, 'trunk', kind='cart')
add('stern', 'Грудина', [3290, 3178, 3153], 620, 'trunk')
add('sac', 'Крижі та куприк', 3393, 900, 'trunk')
add('hyoid', 'Під’язикова кістка', 3201, 160, 'trunk')
for i, f in enumerate([3228, 3229, 3230, 3231, 3232, 3233, 3234, 3235, 3236, 3225, 3226, 3227]):
    add('rib%dL' % i, 'Ребро %d · Л' % (i + 1), f, 360 if i < 10 else 220, 'trunk', 'tube')
for i, f in enumerate([3239, 3242, 3245, 3248, 3251, 3254, 3255]):
    add('cost%dL' % i, 'Реберний хрящ %d · Л' % (i + 1), f, 130, 'trunk', kind='cart')
add('iliumL', 'Тазова кістка · Л', 3288, 1500, 'trunk')
add('clL', 'Ключиця · Л', 3237, 340, 'girdle', 'tube')
add('scL', 'Лопатка · Л', 3279, 1300, 'girdle')
add('front', 'Лобова кістка', 3200, 1300, 'skull')
add('parA', 'Тім’яна кістка · Л', 3274, 800, 'skull')
add('parB', 'Тім’яна кістка · П', 3380, 800, 'skull')
add('occ', 'Потилична кістка', 3309, 1200, 'skull')
add('tempA', 'Скронева кістка · Л', 3281, 900, 'skull')
add('tempB', 'Скронева кістка · П', 3386, 900, 'skull')
add('sphen', 'Клиноподібна кістка', 3394, 900, 'skull')
add('ethm', 'Решітчаста кістка', 3199, 500, 'skull')
add('zygA', 'Вилична кістка · Л', 3287, 380, 'skull')
add('zygB', 'Вилична кістка · П', 3392, 380, 'skull')
add('maxA', 'Верхня щелепа · Л', 3269, 900, 'skull')
add('maxB', 'Верхня щелепа · П', 3375, 900, 'skull')
add('nasA', 'Носова кістка · Л', 3272, 120, 'skull')
add('nasB', 'Носова кістка · П', 3378, 120, 'skull')
add('lacA', 'Сльозова кістка · Л', 3265, 90, 'skull')
add('lacB', 'Сльозова кістка · П', 3371, 90, 'skull')
add('palA', 'Піднебінна кістка · Л', 3273, 200, 'skull')
add('palB', 'Піднебінна кістка · П', 3379, 200, 'skull')
add('conA', 'Нижня носова раковина · Л', 3263, 120, 'skull')
add('conB', 'Нижня носова раковина · П', 3369, 120, 'skull')
add('vomer', 'Леміш', 3395, 200, 'skull')
add('jaw', 'Нижня щелепа', 3289, 1300, 'skull')
for i, f in enumerate([1265, 1266, 1267, 1262, 1264, 1261, 1263, 1279, 1280, 1281, 1277, 1278, 1276, 1275]):
    add('tu%d' % i, 'Верхній зуб %d' % (i % 7 + 1) + (' · Л' if i < 7 else ' · П'), f, 90, 'skull', kind='tooth')
for i, f in enumerate([1258, 1259, 1260, 1255, 1257, 1254, 1256, 1272, 1273, 1274, 1269, 1271, 1268, 1270]):
    add('tl%d' % i, 'Нижній зуб %d' % (i % 7 + 1) + (' · Л' if i < 7 else ' · П'), f, 90, 'skull', kind='tooth')
add('hL', 'Плечова кістка · Л', 3262, 900, 'upper', 'tube')
add('radL', 'Променева кістка · Л', 3277, 420, 'fore', 'tube')
add('ulL', 'Ліктьова кістка · Л', 3286, 480, 'fore', 'tube')
CARPAL = dict(scaph=('Човноподібна кістка', 3278), lunat=('Півмісяцева кістка', 3268), triq=('Тригранна кістка', 3285), pisi=('Горохоподібна кістка', 3276),
              trapm=('Кістка-трапеція', 3283), trapd=('Трапецієподібна кістка', 3284), capit=('Головчаста кістка', 3257), hamat=('Гачкувата кістка', 3261))
for k, (n, f) in CARPAL.items(): add(k + 'L', n + ' · Л', f, 150, 'hand')
MC, MT = [3240, 3243, 3246, 3249, 3252], [3241, 3244, 3247, 3250, 3253]
FP = [[3318, 3188], [3313, 3296, 3183], [3316, 3299, 3186], [3317, 3291, 3187], [3314, 3297, 3184]]
TP = [[3329, 3182], [3328, 3293, 3179], [3311, 3294, 3180], [3312, 3295, 3181], [3315, 3298, 3185]]
for i in range(5):
    add('mc%dL' % i, 'П’ясток %d · Л' % (i + 1), MC[i], 220, 'hand', 'tube')
    for k, f in enumerate(FP[i]): add('f%d%dL' % (i, k + 1), 'Фаланга %d.%d · Л' % (i + 1, k + 1), f, 130 if k < 2 else 90, 'hand', 'tube')
add('femL', 'Стегнова кістка · Л', 3259, 1300, 'thigh', 'tube')
add('patL', 'Надколінок · Л', 3275, 170, 'thigh')
add('tibL', 'Великогомілкова кістка · Л', 3282, 800, 'shank', 'tube')
add('fibL', 'Малогомілкова кістка · Л', 3260, 420, 'shank', 'tube')
TARSAL = dict(talus=('Надп’яткова кістка', 3280, 420), calc=('П’яткова кістка', 3256, 460), navic=('Човноподібна кістка стопи', 3307, 220), cuboi=('Кубоподібна кістка', 3258, 240),
              cune1=('Присередня клиноподібна', 3271, 200), cune2=('Проміжна клиноподібна', 3264, 150), cune3=('Бічна клиноподібна', 3267, 170))
for k, (n, f, t) in TARSAL.items(): add(k + 'L', n + ' · Л', f, t, 'foot')
for i in range(5):
    add('mt%dL' % (i + 1), 'Плесно %d · Л' % (i + 1), MT[i], 240, 'foot', 'tube')
    for k, f in enumerate(TP[i]): add('toe%d%dL' % (i + 1, k + 1), 'Палець стопи %d.%d · Л' % (i + 1, k + 1), f, 110 if k < 1 else 70, 'foot', 'tube')

def load(files, tris):
    vs, fs, n = [], [], 0
    for f in files:
        rows = [l.split() for l in (SOURCE / (f + '.obj')).read_text().splitlines() if l[:2] in ('v ', 'f ')]
        # Positions only: the scan splits vertices by normal, which would block simplification.
        v = np.array([r[1:4] for r in rows if r[0] == 'v'], float)
        t = np.array([[int(c.split('/')[0]) - 1 for c in r[1:4]] for r in rows if r[0] == 'f'])
        m = trimesh.Trimesh(np.round(v, 4), t, process=True)
        vs.append(m.vertices); fs.append(m.faces + n); n += len(m.vertices)
    v, f = np.vstack(vs), np.vstack(fs)
    if len(f) > tris:
        v, f = fast_simplification.simplify(v.astype(np.float32), f.astype(np.int32), target_count=tris, agg=7)
    m = trimesh.Trimesh(v, f, process=True)
    m.update_faces(m.nondegenerate_faces()); m.remove_unreferenced_vertices()
    # Source: x left, y back, z up. Page: x left, y up, z front.
    return np.asarray(m.vertices, float)[:, [0, 2, 1]] * [1, 1, -1], np.asarray(m.faces)

for b in B: b['v'], b['f'] = load(b['files'], b['tris'])
S = {b['id']: b for b in B}
def full(f): return load(['FJ%d' % f], 10 ** 9)[0]

def sphere(p, guess, r):
    for _ in range(25):
        q = p[np.abs(np.linalg.norm(p - guess, axis=1) - r) < 6]
        s = np.linalg.lstsq(np.c_[2 * q, np.ones(len(q))], (q ** 2).sum(1), rcond=None)[0]
        guess, r = s[:3], np.sqrt(s[3] + s[:3] @ s[:3])
    return guess, r
def ends(p, near):
    """Centres of the two ends of an elongated bone, nearest to `near` first."""
    c = p.mean(0); a = np.linalg.svd(p - c, full_matrices=False)[2][0]; t = (p - c) @ a
    lo, hi = p[t < t.min() + .1 * np.ptp(t)].mean(0), p[t > t.max() - .1 * np.ptp(t)].mean(0)
    lo, hi = c + a * ((lo - c) @ a) * 1.03 + (lo - c - a * ((lo - c) @ a)), c + a * ((hi - c) @ a) * 1.03 + (hi - c - a * ((hi - c) @ a))
    return (lo, hi) if np.linalg.norm(lo - near) < np.linalg.norm(hi - near) else (hi, lo)
def span(p, lo, hi): return p[(p[:, 1] >= lo) & (p[:, 1] <= hi)]

fem, hum, tib, fib, rad, uln = [full(f) for f in (3259, 3262, 3282, 3260, 3277, 3286)]
top = span(fem, fem[:, 1].max() - 60, 1e9)
L = {}
L['hip'], hip_r = sphere(top, top[np.argsort(top[:, 0])[:60]].mean(0) + AX(20, 0, 0), 23)
top = span(hum, hum[:, 1].max() - 45, 1e9)
L['shoulder'], sh_r = sphere(top, top[np.argsort(top[:, 0])[:60]].mean(0) + AX(20, 0, 0), 23)
low = span(fem, 0, fem[:, 1].min() + 45); a, b = low[low[:, 0].argmin()], low[low[:, 0].argmax()]
L['knee'] = AX((a[0] + b[0]) / 2, fem[:, 1].min() + 12, (low[:, 2].min() + low[:, 2].max()) / 2 - 4); L['knee_lat'] = unit((b - a) * [1, 0, 1])
low = span(hum, 0, hum[:, 1].min() + 32); a, b = low[low[:, 0].argmin()], low[low[:, 0].argmax()]
L['elbow'] = AX((a[0] + b[0]) / 2, hum[:, 1].min() + 10, low[:, 2].mean()); L['elbow_lat'] = unit(b - a)
talus = S['talusL']['v']; L['ankle'] = AX(talus[:, 0].mean(), talus[:, 1].max() - 6, span(talus, talus[:, 1].max() - 10, 1e9)[:, 2].mean())
eye = full(1317); L['eye'] = (eye.min(0) + eye.max(0)) / 2
print({k: np.round(v, 1).tolist() for k, v in L.items()}, 'hip/shoulder radius', round(hip_r, 1), round(sh_r, 1))

def segment(p, a0, a1, s, b0, b1, t, lat):
    """Carries p from the frame a0->a1 with side direction s to b0->b1 with side t."""
    def frame(u, v): e = unit(u); g = unit(v - e * (v @ e)); return np.array([e, g, np.cross(e, g)])
    q = (p - a0) @ frame(a1 - a0, s).T
    scale = np.linalg.norm(b1 - b0) / np.linalg.norm(a1 - a0)
    lat = np.broadcast_to(lat, len(q))
    return b0 + (q * np.c_[np.full(len(q), scale), lat, lat]) @ frame(b1 - b0, t)
def spin(p, a, axis, angle):
    k, q = unit(axis), p - a; c, s = np.cos(angle), np.sin(angle)
    c, s = np.reshape(c, (-1, 1)), np.reshape(s, (-1, 1))
    return a + q * c + np.cross(k, q) * s + np.outer(q @ k, k) * (1 - c)

def covered(v, t, n):
    """Marks head vertices that see no open space: mouth cavity and the folds behind lips and lids."""
    out = np.zeros(len(v), bool); head = np.where(v[:, 1] > v[:, 1].max() - 260)[0]
    a = v[t]; a = a[a[:, :, 1].max(1) > v[head, 1].min() - 60]; e1, e2 = a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]
    k = np.arange(48) + .5; phi = np.arccos(1 - 2 * k / 48); th = np.pi * (1 + 5 ** .5) * k
    dirs = np.c_[np.cos(th) * np.sin(phi), np.cos(phi), np.sin(th) * np.sin(phi)]
    free = np.zeros(len(v), int)
    for d in dirs:
        p = np.cross(d, e2); det = (e1 * p).sum(1); ok = np.abs(det) > 1e-9; inv = 1 / np.where(ok, det, 1)
        see = head[n[head] @ d > .1]
        for part in np.array_split(see, max(1, len(see) // 200)):
            s = v[part][:, None] + n[part][:, None] * .3 - a[:, 0]
            u = (s * p).sum(2) * inv; q = np.cross(s, e1); w = (q @ d) * inv; far = (q * e2).sum(2) * inv
            free[part] += ~((u >= 0) & (w >= 0) & (u + w <= 1) & (far > 0) & ok).any(1)
    out[head] = free[head] < 4
    return out
def shares(parts, total):  # every bone counts equally, whatever its vertex count
    return np.concatenate([np.full(len(p), np.sqrt(total / len(parts) / len(p)) / 2) for p in parts])
def settle(place, start, weight, need, depth, share, tries=60):
    """Least squares placement: stay near `start`, keep every point `need` mm under the skin."""
    def cost(q):
        d = np.minimum(0, depth(place(q)) - need)
        return np.r_[d * share, (q - start) * weight]
    return least_squares(cost, start, diff_step=1e-3, x_scale=1 / np.asarray(weight, float), max_nfev=tries).x

def fit(name):
    data = json.loads((HERE / (name + '.json')).read_text())
    J = {k: AX(*v) for k, v in data['J'].items()}
    skin = trimesh.Trimesh(np.reshape(data['v'], (-1, 3)), np.reshape(data['tri'], (-1, 3)), process=False)
    sv, sn = np.asarray(skin.vertices), np.asarray(skin.vertex_normals)
    if skin.volume < 0: sn = -sn
    outer = ~covered(sv, np.asarray(skin.faces), sn); print(name, 'covered head vertices', (~outer).sum())
    sv, sn = sv[outer], sn[outer]; tree = cKDTree(sv)
    def depth(p):  # millimetres under the skin, negative outside
        d, i = tree.query(p, k=3); return -((p[:, None] - sv[i]) * sn[i]).sum(2).mean(1)
    J = dict(J); hands = [k for k in J if k.startswith('l-finger')]; raw = {k: J[k] for k in hands}
    for k in hands:  # Rig joints lie near the back of the fingers. Move them to the middle.
        f, i = k[9:].split('-'); a, b = raw['l-finger-%s-%d' % (f, max(1, int(i) - 1))], raw['l-finger-%s-%d' % (f, min(4, int(i) + 1))]
        e = unit(b - a); e1 = unit(np.cross(e, X + .3 * Y)); e2 = np.cross(e, e1); c = raw[k] - e * (5 if i == '4' else 0)
        g = np.array([c + e1 * x + e2 * y for x in range(-10, 11) for y in range(-10, 11) if x * x + y * y <= 100])
        d = np.minimum(tree.query(g)[0], 9) * (depth(g) > 0) - .08 * np.linalg.norm(g - c, axis=1); J[k] = g[d.argmax()]
    j = lambda k: J['l-' + k]
    out = {}

    # Skull: a similarity with small axis differences, anchored at the eyeballs.
    ids = [b['id'] for b in B if b['seg'] == 'skull']
    parts = [S[i]['v'][::3] for i in ids]; pts = np.vstack(parts)
    e0, e1 = L['eye'] * [0, 1, 1], j('eye') * [0, 1, 1]
    def skull(p, q): return spin((p - e0) * q[:3], AX(0, 0, 0), X, q[3]) + e1 + AX(0, q[4], q[5])
    q = settle(lambda q: skull(pts, q), np.array([.95, .95, .95, 0, 0, 0]), np.array([25, 25, 25, 20, .35, .35]), 4, depth, shares(parts, 250))
    for i in ids: out[i] = skull(S[i]['v'], q)
    print(name, 'skull', np.round(q, 3))

    # Trunk: height map through hip, manubrium and atlas; width, depth and shift vary with height.
    atlas = S['sp23']['v']; atlas_c = atlas.mean(0) * [0, 1, 1]; atlas_t = skull(atlas_c[None], q)[0]
    h = np.array([L['hip'][1] - 90, L['hip'][1], S['stern']['v'][:, 1].max(), atlas_c[1], atlas_c[1] + 40])
    t = np.array([0, j('upper-leg')[1], j('clavicle')[1] - 2, atlas_t[1], atlas_t[1] + 40]); t[0] = t[1] - 90 * .96
    lift = PchipInterpolator(h, t, extrapolate=True)
    knots = np.array([L['hip'][1] - 60, L['hip'][1] + 20, 925, 1015, 1110, 1200, 1290, 1375, atlas_c[1]])
    ids = [b['id'] for b in B if b['seg'] == 'trunk']
    parts = [S[i]['v'][::3] for i in ids]; pts = np.vstack(parts); share = shares(parts, 900)
    spine = np.array([S['sp%d' % i]['v'].mean(0) for i in range(23, -1, -1)]); spine = spine[np.argsort(spine[:, 1])]
    def trunk(p, u):
        sx, sz, dz = u.reshape(3, -1)
        y = np.clip(p[:, 1], knots[0], knots[-1]); g = lambda c: PchipInterpolator(knots, c)(y)
        axis = np.interp(p[:, 1], spine[:, 1], spine[:, 2])
        return np.c_[p[:, 0] * g(sx), lift(p[:, 1]), g(dz) + axis - spine[0, 2] + (p[:, 2] - axis) * g(sz)]
    n = len(knots); hip_t = j('upper-leg')
    def cost(u):
        sx, sz, dz = u.reshape(3, -1); d = np.minimum(0, depth(trunk(pts, u)) - 7)
        return np.r_[d * share, (sx - wide) * 14, (sz - .92) * 14, np.diff(sx) * 16, np.diff(sz) * 25, np.diff(dz, 2) * .1,
                     (trunk(L['hip'][None], u)[0] - hip_t) * 2, (trunk(atlas_c[None], u)[0] - atlas_t) * 2]
    wide = .96 + .6 * max(0, j('shoulder')[0] / L['shoulder'][0] - 1)
    u = least_squares(cost, np.r_[np.full(n, wide), np.full(n, .9), np.full(n, hip_t[2] - 25)], diff_step=1e-3, max_nfev=40).x
    for i in ids: out[i] = trunk(S[i]['v'], u)
    print(name, 'trunk width', np.round(u[:n], 2), 'depth', np.round(u[n:2 * n], 2))

    # Shoulder girdle: follow the rib cage, then carry the socket to the shoulder joint.
    shift = j('shoulder') - trunk(L['shoulder'][None], u)[0]
    out['scL'] = trunk(S['scL']['v'], u) + shift
    c = S['clL']['v']; w = np.clip((c[:, 0] - c[:, 0].min()) / np.ptp(c[:, 0]), 0, 1)[:, None]
    out['clL'] = trunk(c, u) + shift * w * w * (3 - 2 * w)
    print(name, 'girdle shift', np.round(shift, 1))

    lat = lambda a, b, p, q: float(np.clip(np.linalg.norm(p - q) / np.linalg.norm(a - b), .86, 1.04))
    # Arm. The scan is supinated, the body is not: turn radius and hand about the forearm axis.
    sh, el, wr = j('shoulder'), j('elbow'), j('hand')
    mcp = [j('finger-%d-%d' % (i + 1, 2 if i == 0 else 1)) for i in range(5)]
    hinge = unit(np.cross(el - sh, wr - el)); hinge *= np.sign(hinge[0])
    out['hL'] = segment(S['hL']['v'], L['shoulder'], L['elbow'], L['elbow_lat'], sh, el, hinge, lat(L['shoulder'], L['elbow'], sh, el))
    hand = np.vstack([S[k + 'L']['v'] for k in ('scaph', 'lunat')]); wrist = hand[hand[:, 1] > hand[:, 1].max() - 8].mean(0)
    rtop, ulow = rad[rad[:, 1] > rad[:, 1].max() - 14].mean(0), uln[uln[:, 1] < uln[:, 1].min() + 14].mean(0)
    heads = [ends(S['mc%dL' % i]['v'], S['capitL']['v'].mean(0)) for i in range(5)]
    radial = unit(mcp[1] - mcp[4]); fl = lat(L['elbow'], wrist, el, wr)
    def forearm(p, a, turn=True):
        w1 = spin(wrist[None], rtop, ulow - rtop, a)[0]
        return segment(spin(p, rtop, ulow - rtop, a) if turn else p, L['elbow'], w1, L['elbow_lat'], el, wr, hinge, fl)
    def aligned(a):
        d = forearm(np.array([heads[1][1], heads[4][1]]), a); return unit(d[0] - d[1]) @ radial
    angle = max(np.radians(np.arange(-150, 151, 2)), key=aligned)
    out['radL'], out['ulL'] = forearm(S['radL']['v'], angle), forearm(S['ulL']['v'], angle, False)
    print(name, 'pronation', round(np.degrees(angle)), 'aligned', round(aligned(angle), 3))
    palm0, palm1 = np.mean([h[1] for h in heads[1:]], 0), np.mean(mcp[1:], 0)
    width = np.linalg.norm(mcp[1] - mcp[4]) / np.linalg.norm(heads[1][1] - heads[4][1])
    def carpus(p): return segment(p, wrist, palm0, heads[1][1] - heads[4][1], wr, palm1, radial, float(np.clip(width, .85, 1.1)))
    for k in CARPAL: out[k + 'L'] = carpus(S[k + 'L']['v'])
    side0, side1 = unit(heads[1][1] - heads[4][1]), radial
    normal0, normal1 = unit(np.cross(palm0 - wrist, side0)), unit(np.cross(palm1 - wr, side1))
    for i in range(5):
        base, head = heads[i]
        # The thumb is turned out of the palm, so its side direction is carried by the carpus.
        s0 = side0; s1 = side1
        out['mc%dL' % i] = segment(S['mc%dL' % i]['v'], base, head, s0, carpus(base[None])[0], mcp[i], s1, .95)
        prev = head
        for k in range(len(FP[i])):
            p = S['f%d%dL' % (i, k + 1)]['v']; a, b = ends(p, prev); first = k + (2 if i == 0 else 1)
            out['f%d%dL' % (i, k + 1)] = segment(p, a, b, s0, j('finger-%d-%d' % (i + 1, first)), j('finger-%d-%d' % (i + 1, first + 1)), s1, .92); prev = b

    # Leg. Half the outward turn of the scanned foot is taken by the shank, as in life.
    hp, kn, an = j('upper-leg'), j('knee'), j('ankle')
    side = unit(X - unit(hp - an) * (X @ unit(hp - an)))
    leg = lat(L['hip'], L['knee'], hp, kn)
    def thigh(p, q):  # the shaft may twist a little (femoral version) and slim down towards the hip
        t = np.clip((p[:, 1] - L['knee'][1]) / (L['hip'][1] - L['knee'][1]), 0, 1)
        return segment(spin(p, L['knee'], L['hip'] - L['knee'], q[1] * t), L['hip'], L['knee'], L['knee_lat'], hp, kn, side, leg * (q[0] * t + q[2] * (1 - t)))
    q = settle(lambda q: thigh(S['femL']['v'], q), np.array([1., 0, 1]), np.array([12, 30, 25]), 5, depth, shares([S['femL']['v']], 150))
    for i in ('femL', 'patL'): out[i] = thigh(S[i]['v'], q)
    print(name, 'thigh', np.round(q, 2))
    mth = [ends(S['mt%dL' % (i + 1)]['v'], S['navicL']['v'].mean(0))[1] for i in range(5)]
    toes = [j('toe-%d-3' % (i + 1)) for i in range(5)]
    flat = lambda v: v * [1, 0, 1]
    # The scanned foot keeps its arches and joints. It is turned and scaled as one piece.
    ids = [b['id'] for b in B if b['seg'] == 'foot']; parts = [S[i]['v'][::2] for i in ids]; pts = np.vstack(parts)
    f0, f1 = flat(np.mean(mth, 0) - L['ankle']), flat(np.mean(toes, 0) - an)
    turn = np.arctan2(f1[0], f1[2]) - np.arctan2(f0[0], f0[2])
    e0, g0 = unit(f0), np.cross(Y, unit(f0))
    def foot(p, q):
        d = p - L['ankle']; a = np.arctan2(f1[0], f1[2]) + q[3]; e1 = AX(np.sin(a), 0, np.cos(a)); g1 = np.cross(Y, e1)
        u = d @ e0; r = np.outer(np.where(u > 0, u * q[0], u * q[7]), e1) + np.outer(d @ g0 * q[1], g1) + np.outer(d[:, 1] * q[2], Y)
        return an + spin(r, AX(0, 0, 0), g1, np.full(len(r), q[4])) + AX(0, q[5], q[6])
    tip0 = max((S['toe12L']['v'] - L['ankle']) @ e0); tip1 = (sv[(sv[:, 1] < an[1]) & (sv[:, 0] > 0)][:, 2].max() - an[2] - 7) / np.cos(np.arctan2(f1[0], f1[2]))
    start = np.array([tip1 / tip0, .95, .9, 0, 0, 0, 0, .9])
    qf = settle(lambda q: foot(pts, q), start, np.array([20, 12, 8, 25, 20, .6, .4, 14]), 3, depth, shares(parts, 300))
    for i in ids: out[i] = foot(S[i]['v'], qf)
    print(name, 'foot', np.round(qf, 2), 'turn', round(np.degrees(turn)))
    sl = lat(L['knee'], L['ankle'], kn, an); heel = foot(L['ankle'][None], qf)[0]
    ids = ['tibL', 'fibL']; turn += qf[3]
    def shank(p, q):
        t = np.clip((L['knee'][1] - p[:, 1]) / (L['knee'][1] - L['ankle'][1]), 0, 1)
        return segment(spin(p, L['ankle'], L['knee'] - L['ankle'], turn * t + q[1] * (1 - t)), L['knee'], L['ankle'], L['knee_lat'], kn, heel, side, sl * (q[0] * (1 - t) + q[2] * t))
    parts = [S[i]['v'] for i in ids]; pts = np.vstack(parts); q = settle(lambda q: shank(pts, q), np.array([1., 0, 1]), np.array([25, 8, 12]), 4, depth, shares(parts, 150))
    for i in ids: out[i] = shank(S[i]['v'], q)
    print(name, 'shank', np.round(q, 2))

    total = worst = 0
    for b in B:
        d = depth(out[b['id']]); total += (d < 0).sum(); worst += len(d)
        if d.min() < -2: print('  %-9s outside %3d%%  deepest %.1f mm' % (b['id'], 100 * (d < 0).mean(), -d.min()))
    print(name, 'vertices outside the skin: %.2f%%' % (100 * total / worst))
    return out, J

def surface(v, f, step=1.5):
    """Points spread evenly over the faces, so that coarse meshes give smooth sections."""
    out = []
    for a, b, c in v[f]:
        k = int(np.ceil(max(np.linalg.norm(b - a), np.linalg.norm(c - a), np.linalg.norm(c - b)) / step))
        u, w = np.meshgrid(np.arange(k + 1), np.arange(k + 1)); ok = u + w <= k
        out.append(a + np.outer(u[ok] / k, b - a) + np.outer(w[ok] / k, c - a))
    return np.vstack(out)
def centreline(v, f, start, curved, bins=9):
    """Section centres and mean radii from the end near `start`. Ribs are measured along their bend."""
    p = surface(v, f)
    if curved:
        near = cKDTree(p).query(p, k=9); i = np.repeat(np.arange(len(p)), 8); g = coo_matrix((near[0][:, 1:].ravel() + 1e-9, (i, near[1][:, 1:].ravel())), (len(p),) * 2).tocsr()
        d = dijkstra(g, directed=False, indices=np.linalg.norm(p - start, axis=1).argmin())
    else:
        c = p.mean(0); e = np.linalg.svd(p - c, full_matrices=False)[2][0]; e = e if (c - start) @ e > 0 else -e; d = (p - c) @ e; d = d - d.min()
    ok = np.isfinite(d); d = d / d[ok].max(); path, radius = [], []
    for i in range(bins):
        s = p[ok & (np.abs(d - (i + .5) / bins) <= .75 / bins)]; c = (s.min(0) + s.max(0)) / 2 if not curved else s.mean(0)
        path.append(c); radius.append(float(np.linalg.norm(s - c, axis=1).mean()))
    a, z = 2 * path[0] - path[1], 2 * path[-1] - path[-2]
    return [path[0] + .45 * (a - path[0])] + path[1:-1] + [path[-1] + .45 * (z - path[-1])], radius

def pack(a, kind): return base64.b64encode(np.asarray(a, kind).tobytes()).decode()
def main():
    result = dict(source='BodyParts3D, © The Database Center for Life Science licensed under CC Attribution 4.0 International', unit=1 / 16, bones=[])
    names = ('ada', 'male')
    with multiprocessing.get_context('fork').Pool(2) as pool: fits = dict(zip(names, pool.map(fit, names)))
    for b in B: result['bones'].append(dict(id=b['id'], name=b['name'], seg=b['seg'], kind=b['kind'], shape=b['shape'], n=len(b['v']), t=len(b['f'])))
    result['tri'] = pack(np.vstack([b['f'] for b in B]), '<u2')
    for n, (out, J) in fits.items():
        result[n] = pack(np.round(np.vstack([out[b['id']] for b in B]) * 16), '<i2')
        guides = {}
        for b in B:
            v = out[b['id']]
            if b['shape'] == 'tube':
                s = {'trunk': AX(0, v[:, 1].max(), -200), 'girdle': AX(0, 1400, 0), 'upper': J['l-shoulder'], 'fore': J['l-elbow'], 'hand': J['l-elbow'],
                     'thigh': J['l-upper-leg'], 'shank': J['l-knee'], 'foot': J['l-ankle']}[b['seg']]
                p, r = centreline(v, b['f'], s, b['seg'] in ('trunk', 'girdle'))
            elif b['shape'] == 'vertebra':
                front = v[v[:, 2] > v[:, 2].max() - .42 * np.ptp(v[:, 2])]; c = front.mean(0) * [0, 1, 1]; hgt = np.ptp(front[:, 1]) * .42
                p, r = [c - Y * hgt, c + Y * hgt], [float(np.abs(front[:, 0]).max() * .8)] * 2
            else:
                c = v.mean(0); e, sv, ax = np.linalg.svd(v - c, full_matrices=False); t = (v - c) @ ax[0]; g = ax[0] * (1 if ax[0] @ [.1, -1, .1] > 0 else -1); h = np.ptp(t) * .4
                p, r = [c - g * h, c, c + g * h], [float(np.linalg.norm((v - c) - np.outer(t, ax[0]), axis=1).mean())] * 3
            guides[b['id']] = dict(path=np.round(p, 1).tolist(), r=np.round(r, 1).tolist())
        result[n + 'Guides'] = guides
    print('bones', len(B), 'vertices', sum(len(b['v']) for b in B), 'triangles', sum(len(b['f']) for b in B))
    (HERE / 'skeleton.json').write_text(json.dumps(result, ensure_ascii=False, separators=(',', ':')) + '\n')
if __name__ == '__main__': main()
