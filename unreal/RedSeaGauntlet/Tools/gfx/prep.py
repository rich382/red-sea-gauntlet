# Red Sea Gauntlet graphics overhaul: asset preparation. Requires numpy + Pillow.
import os, sys, json, math, urllib.request
import numpy as np
from PIL import Image, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import glb
import extras

ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
CACHE = os.environ.get('RSG_CACHE', os.path.join(ROOT, 'Saved', 'GfxCache'))
OUT = os.path.join(ROOT, 'Saved', 'GfxBuild')
os.makedirs(CACHE, exist_ok=True); os.makedirs(OUT, exist_ok=True)
BASE = 'https://huggingface.co/datasets/allenai/objaverse/resolve/main/glbs/'
SRC = {
    'ship': '000-070/b7c97df584824ca682d26daabf401f87',
    'skiff': '000-084/0d4fca4f2e014cd7b6aefd4653b1508c',
    'gun': '000-026/70a737b00d7643978a1884fa026e56c4',
}
manifest = dict(meshes={}, materials={})

def fetch(k):
    p = os.path.join(CACHE, k + '.glb')
    if not os.path.exists(p) or os.path.getsize(p) < 100000:
        req = urllib.request.Request(BASE + SRC[k] + '.glb', headers={'User-Agent': 'rsg-prep'})
        with urllib.request.urlopen(req, timeout=180) as r, open(p + '.part', 'wb') as f:
            f.write(r.read())
        os.replace(p + '.part', p)
    return p

def save(a, name):
    Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(os.path.join(OUT, name + '.png'))

def arr(im):
    return np.asarray(im.convert('RGB'), np.float32) / 255

# glTF (right-handed, Y up) -> Unreal (left-handed, Z up). Swapping two axes flips handedness and keeps winding.
def to_ue(v, fwd):
    x, y, z = v[:, 0], v[:, 1], v[:, 2]
    if fwd == '+x': return np.c_[x, z, y]
    if fwd == '-x': return np.c_[-x, -z, y]
    if fwd == '+z': return np.c_[z, -x, y]
    raise ValueError(fwd)

def model(k, name, fwd, origin, scale, grade=None, rough_min=0.0, metal_max=1.0, size=1024, post=None):
    P, j, buf = glb.load(fetch(k))
    parts = []
    for i in sorted(P):
        m = P[i]; mt = j['materials'][i]; pbr = mt.get('pbrMetallicRoughness', {})
        mn = '%s%d' % (k, i)
        A = arr(glb.image(j, buf, pbr['baseColorTexture']).resize((size, size), Image.LANCZOS))
        if grade: A = grade(A, i)
        O = arr(glb.image(j, buf, pbr['metallicRoughnessTexture']).resize((size, size), Image.LANCZOS))
        if 'occlusionTexture' not in mt: O[..., 0] = 1
        O[..., 1] = np.clip(O[..., 1] * pbr.get('roughnessFactor', 1), rough_min, 1)
        O[..., 2] = np.minimum(O[..., 2] * pbr.get('metallicFactor', 1), metal_max)
        N = arr(glb.image(j, buf, mt['normalTexture']).resize((size, size), Image.LANCZOS))
        N[..., 1] = 1 - N[..., 1]  # OpenGL -> DirectX
        if k == 'ship':
            N[..., :2] = .5 + (N[..., :2] - .5) * (.4 if i == 1 else .7)
        save(A, 'T_%s_A' % mn); save(O, 'T_%s_O' % mn); save(N, 'T_%s_N' % mn)
        manifest['materials'][mn] = dict(kind='pbr')
        p = to_ue((m['p'] - np.array(origin)) * scale, fwd)
        parts.append((mn, dict(p=p, n=to_ue(m['n'], fwd), uv=m['uv'], f=m['f'])))
    if post: parts = post(parts)
    emit(name, parts)
    return parts

def emit(name, parts):
    glb.write_glb(os.path.join(OUT, name + '.glb'), parts)
    a = np.concatenate([m['p'] for _, m in parts])
    manifest['meshes'][name] = dict(slots=[n for n, _ in parts], min=(a.min(0) * 100).round(1).tolist(), max=(a.max(0) * 100).round(1).tolist())
    print(name, manifest['meshes'][name]['min'], manifest['meshes'][name]['max'])

def grade_ship(A, i):
    # tone the saturated red hull down to a weathered oxide red
    l = (A * [.3, .59, .11]).sum(-1, keepdims=True)
    red = np.clip((A[..., :1] - A[..., 1:2]) * 3, 0, 1)
    red = np.clip(red * 1.4, 0, 1)
    paint = np.clip(l * 2.4, 0, 1.6) * (np.array([.30, .31, .30]) if i == 1 else np.array([.36, .13, .10]))
    out = A * (1 - red) * .85 + paint * red
    # tame the cyan bridge glazing
    cy = np.clip((A[..., 2:3] - A[..., :1]) * 4 - .2, 0, 1)
    return out * (1 - cy) + cy * (l * np.array([.35, .45, .55]))

def pbr(mn, tex):
    for s, t in zip('AON', tex): save(t, 'T_%s_%s' % (mn, s))
    manifest['materials'][mn] = dict(kind='pbr')

def dress_ship(parts):
    out = []
    for mn, m in parts:
        if mn == 'ship1':
            deck, shell = extras.split_hull(m)
            out += [(mn, deck), ('livery', shell)]
        else: out.append((mn, m))
    pbr('livery', extras.hull_textures()); pbr('cargo', extras.container_textures())
    out.append(('cargo', extras.cargo()))
    return out

def grade_skiff(A, i):
    return np.clip(A * 1.25 * np.array([1.04, 1.0, .94]), 0, 1)

# ---------- procedural geometry helpers (Unreal space, meters) ----------
def fix_winding(m):
    # In our convention (same as glTF after an axis swap) cross(b-a,c-a) must oppose the normal.
    p, f, n = m['p'], m['f'], m['n']
    c = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
    bad = (c * n[f].sum(1)).sum(1) > 0
    f = f.copy(); f[bad] = f[bad][:, ::-1]; m['f'] = f
    return m

def lathe(profile, a, b, seg=20):
    """profile: list of (t, r) along axis a->b."""
    a = np.array(a, float); b = np.array(b, float); ax = b - a; L = np.linalg.norm(ax); ax /= L
    u = np.cross(ax, [0, 0, 1] if abs(ax[2]) < .9 else [1, 0, 0]); u /= np.linalg.norm(u); v = np.cross(ax, u)
    P, N, UV, F = [], [], [], []
    th = np.linspace(0, 2 * np.pi, seg + 1); rad = np.outer(np.cos(th), u) + np.outer(np.sin(th), v)
    base = 0
    for (t0, r0), (t1, r1) in zip(profile[:-1], profile[1:]):
        sl = (r0 - r1) / max((t1 - t0) * L, 1e-6) if t1 != t0 else (1e3 if r0 > r1 else -1e3)
        nn = rad + ax * sl; nn /= np.linalg.norm(nn, axis=1, keepdims=True)
        for t, r in ((t0, r0), (t1, r1)):
            P.append(a + ax * t * L + rad * r); N.append(nn); UV.append(np.c_[th / 6.283, np.full(seg + 1, t)])
        k = np.arange(seg) + base
        F.append(np.c_[k, k + 1, k + seg + 1]); F.append(np.c_[k + 1, k + seg + 2, k + seg + 1]); base += 2 * (seg + 1)
    return fix_winding(dict(p=np.concatenate(P), n=np.concatenate(N), uv=np.concatenate(UV), f=np.concatenate(F)))

def cyl(a, b, r0, r1=None, seg=20):
    r1 = r0 if r1 is None else r1
    return lathe([(0, 0), (0, r0), (1, r1), (1, 0)], a, b, seg)

# ---------- tileable noise ----------
rng = np.random.default_rng(7)
def fnoise(n, beta=2.0, lo=1, hi=None, aniso=1.0, seed=0):
    r = np.random.default_rng(seed)
    fy = np.fft.fftfreq(n)[:, None] * n; fx = np.fft.fftfreq(n)[None, :] * n
    f = np.sqrt((fx * aniso) ** 2 + fy ** 2); f[0, 0] = 1
    amp = f ** (-beta / 2); amp[f < lo] = 0
    if hi: amp[f > hi] = 0
    z = np.fft.ifft2(np.fft.fft2(r.standard_normal((n, n))) * amp).real
    return (z - z.mean()) / z.std()

def worley(n, cells, seed):
    r = np.random.default_rng(seed)
    pts = r.random((cells, cells, 2))
    g = (np.arange(n) + .5) / n * cells
    X, Y = np.meshgrid(g, g); ix = X.astype(int); iy = Y.astype(int)
    d1 = np.full((n, n), 9.); d2 = d1.copy()
    for oy in (-1, 0, 1):
        for ox in (-1, 0, 1):
            cx = ix + ox; cy = iy + oy; q = pts[cy % cells, cx % cells]
            d = np.hypot(cx + q[..., 0] - X, cy + q[..., 1] - Y)
            d2 = np.where(d < d1, d1, np.minimum(d2, d)); d1 = np.minimum(d1, d)
    return d1, d2

def norm01(a):
    lo, hi = np.percentile(a, [1, 99]); return np.clip((a - lo) / (hi - lo), 0, 1)

def water_tex(n=1024):
    # directional wave spectrum -> slope map (RG) + height (B)
    r = np.random.default_rng(11)
    fy = np.fft.fftfreq(n)[:, None] * n; fx = np.fft.fftfreq(n)[None, :] * n
    f = np.sqrt(fx ** 2 + fy ** 2); f[0, 0] = 1
    dirw = .25 + .75 * (fx / f) ** 2
    amp = (f ** -1.9) * np.exp(-(4 / f) ** 2) * np.exp(-(f / 160) ** 2) * dirw; amp[0, 0] = 0
    F = (r.standard_normal((n, n)) + 1j * r.standard_normal((n, n))) * amp
    h = np.fft.ifft2(F).real
    gx = np.fft.ifft2(F * 1j * fx).real; gy = np.fft.ifft2(F * 1j * fy).real
    s = 1 / (np.sqrt((gx ** 2 + gy ** 2).mean() / 2) * 3.2)
    save(np.dstack([.5 + .5 * gx * s, .5 + .5 * gy * s, norm01(h)]), 'T_WaterSlope')

def foam_tex(n=1024):
    d1, d2 = worley(n, 14, 1); e1, e2 = worley(n, 40, 2)
    warp = fnoise(n, 2.2, 2, 60, seed=3)
    idx = np.arange(n)
    def wp(a, k):
        ox = (warp * k).astype(int); oy = (np.roll(warp, 300, 0) * k).astype(int)
        return a[(idx[:, None] + oy) % n, (idx[None, :] + ox) % n]
    web = 1 - np.clip((d2 - d1) * 2.2, 0, 1); web2 = 1 - np.clip((e2 - e1) * 2.0, 0, 1)
    cloud = norm01(fnoise(n, 2.4, 2, 200, seed=4))
    foam = norm01(wp(web, 18) * .45 + wp(web2, 6) * .3 + cloud * .6)
    fine = norm01(fnoise(n, 1.6, 8, 300, seed=5))
    macro = norm01(fnoise(n, 3.0, 1, 40, seed=6))
    save(np.dstack([foam, fine, macro]), 'T_WaterFoam')

def puff_tex(n=256):
    g = (np.arange(n) + .5) / n * 2 - 1; X, Y = np.meshgrid(g, g); R = np.hypot(X, Y)
    nz = norm01(fnoise(n, 2.6, 3, 60, seed=8)); nz2 = norm01(fnoise(n, 2.0, 6, 100, seed=9))
    fall = np.clip(1 - R, 0, 1)
    smoke = np.clip(fall * 1.4 - (1 - nz) * .45, 0, 1) ** 1.4 * np.clip(fall * 2.5, 0, 1)
    glow = np.clip(1 - R, 0, 1) ** 2.5
    spray = np.clip(fall * 1.3 - (1 - nz2) * .45 - (1 - nz) * .3, 0, 1) ** 1.3 * np.clip(fall * 2.5, 0, 1)
    save(np.dstack([smoke, glow, spray]), 'T_FxAtlas')

# ---------- coastline ----------
def coast():
    # A long arid range sitting on the -Y side of the route. Units: meters.
    nx, ny = 420, 90
    xs = np.linspace(-9000, 11000, nx); ys = np.linspace(3200, 9000, ny)
    X, Y = np.meshgrid(xs, ys)
    big = fnoise(512, 3.0, 2, 200, seed=21); ridge = 1 - np.abs(fnoise(512, 3.6, 2, 60, seed=22)) / 2.5
    def smp(a, u, v):
        n = a.shape[0]; return a[(v * n).astype(int) % n, (u * n).astype(int) % n]
    u = (X - xs[0]) / 14000; v = (Y - ys[0]) / 14000
    t = (Y - ys[0]) / (ys[-1] - ys[0])
    shore = .10 + .06 * smp(big, u * .7, v * 0 + .3)
    ramp = np.clip((t - shore) / .45, 0, 1)
    ends = np.clip(np.minimum(X - xs[0], xs[-1] - X) / 3500, 0, 1)
    H = (ramp ** 1.3) * (200 + 260 * np.clip(smp(ridge, u * .8, v * .8), 0, 1) ** 1.5 + 110 * smp(big, u, v)) * ends ** 1.5 - 60
    H += np.clip((t - shore) / .12, 0, 1) * 90 * ends
    gy, gx = np.gradient(H, ys, xs)
    N = np.dstack([-gx, -gy, np.ones_like(H)]); N /= np.linalg.norm(N, axis=2, keepdims=True)
    P = np.dstack([X, -Y, H]).reshape(-1, 3); N[..., 1] *= -1
    UV = np.dstack([(X - xs[0]) / 20000, t]).reshape(-1, 2)
    i = (np.arange(ny - 1)[:, None] * nx + np.arange(nx - 1)[None, :]).ravel()
    F = np.r_[np.c_[i, i + 1, i + nx], np.c_[i + 1, i + nx + 1, i + nx]]
    emit('SM_Coast', [('coast', fix_winding(dict(p=P, n=N.reshape(-1, 3), uv=UV, f=F)))])
    # albedo
    W, Hh = 2048, 512
    a = np.asarray(Image.fromarray(H.astype(np.float32)).resize((W, Hh), Image.BILINEAR))
    s = np.asarray(Image.fromarray(N[..., 2].astype(np.float32)).resize((W, Hh), Image.BILINEAR))
    nz = np.tile(fnoise(512, 2.2, 4, 250, seed=23), (1, 4))
    sand = np.array([.66, .55, .40]); rock = np.array([.50, .39, .29]); dark = np.array([.38, .30, .24])
    k = np.clip((.99 - s) * 10 + nz * .2, 0, 1)[..., None]
    c = sand * (1 - k) + rock * k
    c = c * (1 - np.clip(a / 900, 0, .5)[..., None]) + dark * np.clip(a / 900, 0, .5)[..., None]
    gul = np.tile(fnoise(512, 2.0, 6, 250, aniso=.35, seed=24), (1, 4))
    c = c * (1 + .10 * nz[..., None] + .08 * gul[..., None] * k) * (1 + .06 * np.sin(a / 22 + nz)[..., None])
    save(c, 'T_coast_A'); manifest['materials']['coast'] = dict(kind='flat', rough=.95)

def cannon():
    red = [cyl((0, 0, 0), (0, 0, .08), .28), cyl((0, 0, .08), (0, 0, .75), .13, .11), cyl((0, 0, .7), (0, 0, .8), .17),
           cyl((0, -.2, 1.0), (0, .2, 1.0), .12), cyl((0, .14, .78), (0, .14, 1.0), .07), cyl((0, -.14, .78), (0, -.14, 1.0), .07),
           cyl((-.35, 0, 1.0), (.7, 0, 1.08), .1, .08), cyl((.2, 0, 1.04), (.26, 0, 1.045), .14)]
    steel = [cyl((.7, 0, 1.08), (1.15, 0, 1.115), .08, .05), cyl((1.15, 0, 1.115), (1.25, 0, 1.122), .065),
             cyl((-.1, -.45, 1.0), (-.1, .45, 1.0), .025), cyl((-.1, -.45, 1.0), (-.1, -.3, 1.0), .04), cyl((-.1, .3, 1.0), (-.1, .45, 1.0), .04)]
    emit('SM_Cannon2', [('redpaint', glb.merge(red)), ('steel', glb.merge(steel))])
    manifest['materials']['redpaint'] = dict(kind='const', color=[.45, .04, .02], rough=.4, metal=0)
    manifest['materials']['steel'] = dict(kind='const', color=[.55, .55, .56], rough=.35, metal=1)

def probe():
    # asymmetric tetra-ish box spanning (0,0,0)-(4,2,1)
    p = np.array([[0, 0, 0], [4, 0, 0], [0, 2, 0], [0, 0, 1], [4, 2, 0], [4, 0, 1], [0, 2, 1], [4, 2, 1]], float)
    f = np.array([[0, 1, 4], [0, 4, 2], [3, 5, 7], [3, 7, 6], [0, 1, 5], [0, 5, 3], [2, 4, 7], [2, 7, 6], [0, 2, 6], [0, 6, 3], [1, 4, 7], [1, 7, 5]])
    c = p[f].mean(1) - [2, 1, .5]
    q = p[f].reshape(-1, 3); n = np.repeat(c / np.linalg.norm(c, axis=1, keepdims=True), 3, 0)
    glb.write_glb(os.path.join(OUT, 'SM_Probe.glb'), [('probe', fix_winding(dict(p=q, n=n, uv=np.zeros((len(q), 2)), f=np.arange(len(q)).reshape(-1, 3))))])

def crew():
    # pre-posed Rocketbox characters (see CREDITS.md)
    D = os.path.join(HERE, 'crew')
    for k, rough in json.load(open(os.path.join(D, 'crew.json'))).items():
        A = arr(Image.open(os.path.join(D, k + '_A.jpg')))
        if rough is None:
            O = arr(Image.open(os.path.join(D, k + '_O.png'))); N = np.ones((64, 64, 3)) * [.5, .5, 1]
        else:
            N = arr(Image.open(os.path.join(D, k + '_N.jpg'))).copy()
            N[..., 1] = 1 - N[..., 1]  # OpenGL -> DirectX
            O = np.ones((64, 64, 3)) * [1, rough, 0]
        pbr(k, (A, O, N))
    z = np.load(os.path.join(D, 'crew.npz')); M = {}
    for key in z.files:
        name, mat, a = key.split('|')
        M.setdefault(name, {}).setdefault(mat, {})[a] = z[key].astype(np.int64 if a == 'f' else float)
    for name, parts in M.items():
        emit(name, [(k, fix_winding(m)) for k, m in parts.items()])

def deck_assets():
    import deck, weapons, sfx
    D = os.path.join(HERE, 'deck')
    for k, rough in json.load(open(os.path.join(D, 'chars.json'))).items():
        N = arr(Image.open(os.path.join(D, k + '_N.jpg'))).copy(); N[..., 1] = 1 - N[..., 1]
        pbr(k, (arr(Image.open(os.path.join(D, k + '_A.jpg'))), np.ones((64, 64, 3)) * [1, rough, 0], N))
    for k in list(json.load(open(os.path.join(HERE, 'crew', 'crew.json')))) + ['cargo']:
        manifest['materials'].setdefault(k, dict(kind='reuse'))
    for mod in (deck, weapons):
        for k, tx in mod.textures().items(): pbr(k, tx)
        manifest['materials'].update(mod.CONST)
    z = np.load(os.path.join(D, 'chars.npz')); M = {}
    sc = dict(p=1 / 2000., n=1 / 127., uv=1 / 16384.)
    for key in z.files:
        name, mat, a = key.split('|')
        M.setdefault(name, {}).setdefault(mat, {})[a] = z[key].astype(np.int64) if a == 'f' else z[key] * sc[a]
    for name, parts in M.items():
        for m in parts.values(): m['n'] = m['n'] / np.maximum(np.linalg.norm(m['n'], axis=1, keepdims=True), 1e-6)
        emit(name, [(k, fix_winding(m)) for k, m in parts.items()])
    emit('SM_Deck', deck.build()); emit('SM_Medkit', deck.medkit())
    for k in ('carbine', 'shotgun', 'pistol'): emit('SM_W_' + k, getattr(weapons, k)()[0])
    manifest['sounds'] = sfx.write(OUT)

if __name__ == '__main__' and '--deck' in sys.argv:
    probe(); deck_assets(); manifest['only'] = True
    json.dump(manifest, open(os.path.join(OUT, 'manifest.json'), 'w'), indent=1)
    print('PREP OK')
elif __name__ == '__main__':
    probe()
    S = 70 / 127.07
    model('ship', 'SM_Ship2', '+x', (3.1, 39.3, 13.55), S, grade_ship, rough_min=.45, metal_max=.35, post=dress_ship)
    model('skiff', 'SM_Skiff2', '+z', (0, 0, 3.5), 7.0 / 402.4, grade_skiff, rough_min=.5)
    # pivot under the receiver, on the ground; enlarged for readability
    gun = model('gun', 'SM_Gun2', '-x', (.3, -.38, 0), 1.25, None, rough_min=.35, size=512)
    # tripod removed for the pintle-mounted version
    emit('SM_Gun3', [(k, m) for k, m in gun if k not in ('gun1', 'gun8', 'gun9')])
    crew()
    deck_assets()
    cannon(); coast(); water_tex(); foam_tex(); save(extras.fx_atlas(), 'T_FxSheet')
    json.dump(manifest, open(os.path.join(OUT, 'manifest.json'), 'w'), indent=1)
    print('PREP OK')
