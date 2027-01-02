# Hull livery, deck cargo and effect sprites. Units: meters, Unreal axes.
import os
import numpy as np
from PIL import Image, ImageFilter, ImageDraw
import glb

HERE = os.path.dirname(os.path.abspath(__file__))

def fnoise(h, w, beta=2.0, lo=1, hi=None, ax=1.0, ay=1.0, seed=0):
    r = np.random.default_rng(seed)
    fy = np.fft.fftfreq(h)[:, None] * h; fx = np.fft.fftfreq(w)[None, :] * w
    f = np.sqrt((fx * ax) ** 2 + (fy * ay) ** 2); f[0, 0] = 1
    amp = f ** (-beta / 2); amp[f < lo] = 0
    if hi: amp[f > hi] = 0
    z = np.fft.ifft2(np.fft.fft2(r.standard_normal((h, w))) * amp).real
    return ((z - z.mean()) / z.std()).astype(np.float32)

def worley(n, cells, seed):
    r = np.random.default_rng(seed)
    pts = r.random((cells, cells, 2))
    g = (np.arange(n) + .5) / n * cells
    X, Y = np.meshgrid(g, g); ix = X.astype(int); iy = Y.astype(int)
    d1 = np.full((n, n), 9.)
    for oy in (-1, 0, 1):
        for ox in (-1, 0, 1):
            cx = ix + ox; cy = iy + oy; q = pts[cy % cells, cx % cells]
            d1 = np.minimum(d1, np.hypot(cx + q[..., 0] - X, cy + q[..., 1] - Y))
    return d1.astype(np.float32)

def n01(a):
    lo, hi = np.percentile(a, [1, 99]); return np.clip((a - lo) / (hi - lo), 0, 1)

def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def mask(name, w, h):
    im = Image.open(os.path.join(HERE, 'masks', name + '.png')).convert('L').resize((max(1, int(w)), max(1, int(h))), Image.LANCZOS)
    return np.asarray(im, np.float32) / 255

def aspect(name):
    im = Image.open(os.path.join(HERE, 'masks', name + '.png')); return im.width / im.height

def stamp(dst, m, x, y):
    x, y = int(x), int(y); h, w = m.shape
    dst[y:y + h, x:x + w] = np.maximum(dst[y:y + h, x:x + w], m)

def to_normal(h, k):
    gy, gx = np.gradient(h)
    n = np.dstack([-gx * k, -gy * k, np.ones_like(h)])  # DirectX: +G down
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * .5 + .5

def mix(a, b, t):
    t = t[..., None] if np.ndim(t) == 2 else t
    return a * (1 - t) + np.asarray(b, np.float32) * t

def fix_winding(m):
    p, f, n = m['p'], m['f'], m['n']
    c = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
    bad = (c * n[f].sum(1)).sum(1) > 0
    f = f.copy(); f[bad] = f[bad][:, ::-1]; m['f'] = f
    return m

def subset(m, sel):
    f = m['f'][sel]; u, inv = np.unique(f, return_inverse=True)
    return dict(p=m['p'][u], n=m['n'][u], uv=m['uv'][u], f=inv.reshape(-1, 3))

# ---------------- hull livery ----------------
X0, X1, Z0, Z1 = -36.0, 36.0, -3.4, 4.6

def split_hull(m):
    """Return (deck/inner mesh with original UVs, outer shell with planar livery UVs)."""
    t = m['p'][m['f']]; c = t.mean(1); vn = m['n'][m['f']].mean(1)
    fn = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]); fn /= np.linalg.norm(fn, axis=1, keepdims=True) + 1e-12
    fn *= np.where((fn * vn).sum(1) < 0, -1, 1)[:, None]
    outward = (fn[:, 1] * c[:, 1] > 0.05) | ((abs(c[:, 0]) > 28) & (fn[:, 0] * c[:, 0] > 0)) | (c[:, 2] < 1.5)
    shell = (abs(fn[:, 2]) < 0.75) & outward
    parts = []
    for side in (0, 1):
        s = subset(m, shell & ((c[:, 1] >= 0) == (side == 0)))
        u = (s['p'][:, 0] - X0) / (X1 - X0)
        # seen from +Y, +X is to the right; from -Y it is to the left
        if side == 1: u = 1 - u
        v = (Z1 - s['p'][:, 2]) / (Z1 - Z0)
        v = np.clip(v, .004, .996) * .5 + side * .5
        s['uv'] = np.c_[u, v]; parts.append(s)
    return subset(m, ~shell), glb.merge(parts)

def hull_textures(W=4096, H=512):
    r = np.random.default_rng(41)
    A_all, O_all, N_all = [], [], []
    px = W / (X1 - X0); pz = H / (Z1 - Z0)
    for side in (0, 1):
        xs = X0 + (np.arange(W) + .5) / px
        if side == 1: xs = xs[::-1]
        zs = Z1 - (np.arange(H) + .5) / pz
        X, Z = np.meshgrid(xs, zs)
        top = np.interp(X, [-17.5, -14.5, 13.0, 16.0], [4.38, 2.62, 2.62, 4.42])
        big = fnoise(H, W, 2.6, 2, 200, ax=1.0, ay=8, seed=50 + side)
        fine = fnoise(H, W, 1.6, 20, 900, ay=8, seed=60 + side)
        streak = fnoise(H, W, 1.8, 4, 1200, ax=0.12, ay=60, seed=70 + side)
        # plates
        row = np.floor((Z + 4) / 1.3); off = (row % 2) * 2.5
        col = np.floor((X + 40 + off) / 5.0)
        pid = (row * 31 + col * 17).astype(int) % 97
        plate = (np.random.default_rng(3).random(97)[pid] - .5).astype(np.float32)
        sz = np.abs(((Z + 4) / 1.3 + .5) % 1 - .5) * 1.3; sx = np.abs(((X + 40 + off) / 5 + .5) % 1 - .5) * 5
        seam = np.exp(-(np.minimum(sz, sx) / .025) ** 2)
        rib = np.exp(-((np.abs((X / .8 + .5) % 1 - .5)) * .8 / .12) ** 2)
        navy = np.array([.13, .19, .30], np.float32); red = np.array([.42, .13, .10], np.float32)
        white = np.array([.80, .80, .77], np.float32); gold = np.array([.78, .55, .18], np.float32)
        C = np.ones((H, W, 3), np.float32) * navy
        C = mix(C, red, ss(.62, .58, Z))
        C = mix(C, np.array([.07, .08, .10]), ss(.58, .61, Z) * ss(.86, .83, Z))
        d = top - Z
        C = mix(C, white, ss(.16, .19, d) * ss(.40, .37, d))
        C = mix(C, gold, ss(.46, .48, d) * ss(.56, .54, d))
        # lettering
        L = np.zeros((H, W), np.float32)
        def put(nm, xc, zc, hm):
            w = hm * aspect(nm); m = mask(nm, w * px, hm * pz)
            u = (xc - X0) if side == 0 else (X1 - xc)
            stamp(L, m, u * px - m.shape[1] / 2, (Z1 - zc) * pz - m.shape[0] / 2)
        put('line', -0.5, 1.45, .85)
        put('name', 21.5, 3.2, .62)
        put('imo', -24, 3.3, .28)
        # plimsoll
        rr = np.hypot(X - 9.0, Z - 1.45)
        L = np.maximum(L, ((abs(rr - .28) < .035) | ((abs(Z - 1.45) < .035) & (abs(X - 9) < .45))).astype(np.float32))
        for xm in (26.5, -27.0, 10.2):
            tick = (abs(X - xm) < .09) & (((Z * 5) % 1) < .5) & (Z < 1.9) & (Z > -.5)
            L = np.maximum(L, tick.astype(np.float32))
        wear = np.clip(1 - ss(1.2, 2.4, fine + big * .6) * .7, 0, 1)
        C = mix(C, white, L * wear)
        # hawse pipe
        hp = np.hypot((X - 29.0) * .8, Z - 3.0)
        C = mix(C, np.array([.03, .03, .03]), ss(.42, .36, hp))
        C *= (1 + plate * .22 + big * .08 + fine * .025 - seam * .18)[..., None]
        # rust streaks from scuppers and the hawse
        R = np.zeros((H, W), np.float32)
        src = [(x, np.interp(x, [-17.5, -14.5, 13.0, 16.0], [4.38, 2.62, 2.62, 4.42]) - .12, r.uniform(.05, .16), r.uniform(.6, 2.2), r.uniform(.3, .8)) for x in r.uniform(-32, 30, 80)]
        src += [(29.0, 2.8, .35, 3.0, 1.0), (28.6, 2.8, .2, 2.2, .8), (29.5, 2.9, .15, 1.6, .7)]
        for x, z, w, ln, s in src:
            u = (x - X0) if side == 0 else (X1 - x); ci = int(u * px); hw_ = int(w * px * 4)
            a, b = max(0, ci - hw_), min(W, ci + hw_)
            if b <= a: continue
            dx = (X[:, a:b] - x); dz = z - Z[:, a:b]
            k = np.exp(-(dx / (w * (1 + np.maximum(dz, 0) * .5))) ** 2) * np.clip(1 - dz / ln, 0, 1) * (dz > 0) * s
            R[:, a:b] = np.maximum(R[:, a:b], k)
        R = np.clip(R * (.65 + .45 * streak), 0, 1) + np.clip(streak - 1.6, 0, 1) * .25 * ss(0, .5, d)
        R = np.clip(R, 0, 1)
        C = mix(C, np.array([.36, .19, .10]), R * .65)
        grime = ss(1.6, .6, Z) * np.clip(.5 + .4 * big, 0, 1)
        C *= (1 - .18 * grime)[..., None]
        algae = ss(.25, -.3, Z + big * .08)
        C = mix(C, np.array([.13, .15, .09]), algae * .55)
        rough = np.clip(.42 + plate * .12 + big * .05 + R * .4 + algae * .3, .25, .95)
        rough = np.where(Z < .5, rough * .6, rough)
        hgt = -seam * 1.0 + rib * .8 + big * 1.2 + fine * .08
        A_all.append(C); O_all.append(np.dstack([1 - seam * .3, rough, np.full_like(rough, .1)])); N_all.append(to_normal(hgt, .8))
    return np.concatenate(A_all), np.concatenate(O_all), np.concatenate(N_all)

# ---------------- containers ----------------
PAL = [(.50, .16, .11), (.13, .27, .45), (.16, .36, .27), (.72, .45, .13), (.70, .70, .67), (.12, .40, .45), (.42, .43, .45), (.45, .20, .14)]

def container_textures():
    # 2048x2048: 8 rows of 256. cols 0-1023 side, 1024-1407 end doors, 1408-2047 roof
    S = 2048; A = np.zeros((S, S, 3), np.float32); O = np.zeros((S, S, 3), np.float32); Hh = np.zeros((S, S), np.float32)
    nz = fnoise(S, S, 2.0, 8, 600, seed=90); st = fnoise(S, S, 1.8, 8, 900, ax=.15, ay=3, seed=91)
    yy, xx = np.mgrid[0:256, 0:S].astype(np.float32)
    for i, colr in enumerate(PAL):
        n = nz[i * 256:(i + 1) * 256]; s = st[i * 256:(i + 1) * 256]
        C = np.ones((256, S, 3), np.float32) * colr
        corr = np.clip(np.sin(xx / 1024 * 2 * np.pi * 26) * 1.6, -1, 1)
        lx = np.where(xx < 1024, xx, np.where(xx < 1408, xx - 1024, xx - 1408)); lw = np.where(xx < 1024, 1024, np.where(xx < 1408, 384, 640))
        edge = np.minimum(np.minimum(lx, lw - 1 - lx) * np.where(xx < 1024, .6, 1), np.minimum(yy, 255 - yy))
        frame = edge < 12
        h = np.where(frame, 3.0, corr * 2.0)
        door = (xx >= 1024) & (xx < 1408)
        bars = door & (np.abs(((lx - 48) % 96) - 48) < 4) & ~frame
        h = np.where(door & ~frame, np.clip(np.sin(yy / 40) * 1.5, -1, 1), h); h = np.where(bars, 3.5, h)
        if i in (0, 1, 2, 3, 4, 5):
            nm = 'c%d' % (i % 4); hm = 80; w = min(700, hm * aspect(nm) * 1.6)
            L = np.zeros((256, S), np.float32); stamp(L, mask(nm, w, hm), 512 - w / 2, 80)
            C = mix(C, (.12, .2, .35) if i == 4 else (.85, .85, .82), L * .9)
        L = np.zeros((256, S), np.float32); stamp(L, mask('code', 150, 14), 1230, 40); stamp(L, mask('code', 220, 12), 760, 28)
        C = mix(C, (.1, .1, .1) if i == 4 else (.85, .85, .85), L)
        C = np.where(bars[..., None], C * .6 + .12, C)
        C = np.where((door & (abs(lx - 192) < 3))[..., None], .05, C)
        C *= (1 - .22 * (frame))[..., None]
        C *= (1 + .07 * corr * (xx < 1024) + .06 * n)[..., None]
        rust = np.clip((n * .6 + s * .6 - 1.3) * .8 + (edge < 22) * np.clip(n - .3, 0, 1) * .5, 0, 1)
        C = mix(C, (.33, .18, .10), rust * .6)
        C *= (1 - .2 * ss(150, 256, yy) * (xx < 1408))[..., None]
        A[i * 256:(i + 1) * 256] = C; Hh[i * 256:(i + 1) * 256] = h
        O[i * 256:(i + 1) * 256] = np.dstack([.8 + .2 * (h > 0) - .1 * (edge < 16) * ~frame, np.clip(.55 + .08 * n + .3 * rust, 0, 1), np.full_like(n, .15)])
    return A, np.clip(O, 0, 1), to_normal(Hh, .5)

def box(c, s, row):
    """c = centre of base, s = size (x,y,z)."""
    cx, cy, cz = c; hx, hy, hz = s[0] / 2, s[1] / 2, s[2]
    v0, v1 = (row * 256 + 2) / 2048, (row * 256 + 254) / 2048
    P, N, UV, F = [], [], [], []
    def quad(o, r, u, n, u0, u1):
        o, r, u = map(np.array, (o, r, u)); b = len(P)
        P.extend([o, o + r, o + r + u, o + u]); N.extend([n] * 4)
        a, e = (u0 + 3) / 2048, (u1 - 3) / 2048
        UV.extend([(a, v1), (e, v1), (e, v0), (a, v0)]); F.extend([(b, b + 1, b + 2), (b, b + 2, b + 3)])
    X, Y, Z = (2 * hx, 0, 0), (0, 2 * hy, 0), (0, 0, hz)
    # In Unreal (left-handed) looking toward -Y puts +X on the right.
    quad((cx - hx, cy + hy, cz), X, Z, (0, 1, 0), 0, 1024)
    quad((cx + hx, cy - hy, cz), (-2 * hx, 0, 0), Z, (0, -1, 0), 0, 1024)
    quad((cx + hx, cy + hy, cz), (0, -2 * hy, 0), Z, (1, 0, 0), 1024, 1408)
    quad((cx - hx, cy - hy, cz), Y, Z, (-1, 0, 0), 1024, 1408)
    quad((cx - hx, cy - hy, cz + hz), X, Y, (0, 0, 1), 1408, 2048)
    return fix_winding(dict(p=np.array(P, float), n=np.array(N, float), uv=np.array(UV, float), f=np.array(F)))

CARGO_Z = 3.95; CH = 2.1
def cargo():
    r = np.random.default_rng(12); L = []
    # (x centre, length, stack heights for rows y=-2.7, 0, 2.7)
    bays = [(-10.1, 7.6, (2, 1, 1)), (0.0, 7.8, (1, 1, 1)), (10.3, 7.6, (2, 1, 1))]
    for x, ln, st in bays:
        for y, k in zip((-2.7, 0.0, 2.7), st):
            for i in range(k):
                L.append(box((x + r.uniform(-.05, .05), y, CARGO_Z + i * CH), (ln, 2.55, CH - .02), int(r.integers(0, 8))))
    return glb.merge(L)

# ---------------- effect sprites ----------------
def billow(n, seed, lobes=60):
    r = np.random.default_rng(seed)
    g = (np.arange(n) + .5) / n * 2 - 1; X, Y = np.meshgrid(g, g)
    wx = fnoise(n, n, 2.6, 3, 100, seed=seed + 1) * .045; wy = fnoise(n, n, 2.6, 3, 100, seed=seed + 2) * .045
    Xw, Yw = (X + wx).astype(np.float32), (Y + wy).astype(np.float32)
    h = np.zeros((n, n), np.float32)
    for i in range(lobes):
        a = r.uniform(0, 6.283); d = .6 * np.sqrt(r.uniform(0, 1))
        rad = r.uniform(.16, .32) * (1.2 - d * .7)
        cx, cy = np.cos(a) * d, np.sin(a) * d
        q = np.sqrt(np.maximum(0, rad * rad - (Xw - cx) ** 2 - (Yw - cy) ** 2))
        base = .55 * np.sqrt(max(0, 1 - (d / .8) ** 2))
        h = np.maximum(h, np.where(q > 0, base * np.minimum(1, q / rad * 2.5) + q * .7, 0))
    h = np.maximum(h, .5 * np.sqrt(np.maximum(0, 1 - (Xw ** 2 + Yw ** 2) / .3)))
    det = 1 - worley(n, 12, seed + 3); det2 = 1 - worley(n, 28, seed + 4)
    fz = fnoise(n, n, 2.4, 4, 200, seed=seed + 5)
    h2 = h + (det * .07 + det2 * .035 + fz * .04) * ss(0, .2, h)
    R = np.hypot(X, Y); edge = ss(.98, .82, R)
    def blur(v, k):
        return np.asarray(Image.fromarray(np.clip(v * 255, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(n / k)), np.float32) / 255
    dens = blur(np.clip(h2 / .8, 0, 1), 45)
    dens = np.clip(dens + fz * .07 * ss(0, .15, dens), 0, 1) * edge
    hs = blur(np.clip(h2 / .9, 0, 1), 70)
    gy, gx = np.gradient(hs * n * .3)
    nrm = np.dstack([-gx, -gy, np.ones_like(gx)]); nrm /= np.linalg.norm(nrm, axis=2, keepdims=True)
    Ld = np.array([-.35, -.8, .5]); Ld /= np.linalg.norm(Ld)
    lam = np.clip((nrm * Ld).sum(2), 0, 1)
    occ = np.zeros_like(hs)
    for k in range(1, 14):
        sh = np.roll(hs, int(k * n / 50), 0); sh[:int(k * n / 50)] = 0
        occ += np.maximum(0, sh - hs)
    light = np.clip(.25 + .7 * lam - occ * .25 - Y * .25, 0, 1)
    light = blur(light, 90)
    big = n01(fnoise(n, n, 2.8, 3, 60, seed=seed + 6))
    heat = n01(det * .35 + det2 * .15 + big * .9 + n01(fz) * .3)
    return np.dstack([dens, light, heat])

def fx_atlas(n=512):
    g = (np.arange(n) + .5) / n * 2 - 1; X, Y = np.meshgrid(g, g); R = np.hypot(X, Y)
    edge = ss(.98, .85, R)
    tiles = [billow(n, 100 + 10 * i) for i in range(4)]
    # 4,5 spray
    for s in (0, 1):
        a = n01(fnoise(n, n, 2.2, 3, 200, seed=200 + s)); b = n01(fnoise(n, n, 1.5, 16, 250, seed=210 + s))
        d = np.clip((1 - R) * 1.5 - (1 - a) * .7 - (1 - b) * .35, 0, 1) * edge
        drops = (worley(n, 40, 220 + s) < .16) * ss(.9, .3, R) * (a > .45)
        d = np.maximum(d * .9, drops * .7)
        tiles.append(np.dstack([d, np.clip(.7 - Y * .3 + (a - .5) * .4, 0, 1), b]))
    # 6 wisp
    a = n01(fnoise(n, n, 2.8, 2, 100, seed=230))
    tiles.append(np.dstack([np.clip((1 - R) * 1.6 - (1 - a) * .8, 0, 1) ** 1.5 * edge, np.clip(.6 - Y * .35 + (a - .5) * .5, 0, 1), a]))
    # 7 debris chunk
    ang = np.arctan2(Y, X)
    im = Image.new('L', (n, n)); ImageDraw.Draw(im).polygon([(n * (.5 + x * .5), n * (.5 + y * .5)) for x, y in [(-.8, -.2), (-.2, -.45), (.5, -.3), (.85, .1), (.3, .25), (-.1, .45), (-.6, .3)]], fill=255)
    d = np.asarray(im.filter(ImageFilter.GaussianBlur(2)), np.float32) / 255
    tiles.append(np.dstack([d, np.clip(.5 - Y * .6, 0, 1), n01(fnoise(n, n, 2, 4, 60, seed=240))]))
    # 8 soft glow
    gl = np.exp(-R * R * 6) * edge
    tiles.append(np.dstack([gl, gl, gl]))
    # 9 streak (u along length, head at +x)
    u = (X + 1) / 2
    st = np.exp(-(Y / .35) ** 2) * (u ** 1.5) * ss(1, .93, u) * ss(.98, .8, abs(Y))
    tiles.append(np.dstack([st, st, st]))
    # 10 flare star
    core = np.exp(-R * R * 60); halo = np.exp(-R * 5) * .55
    rays = (np.exp(-abs(Y) * 40) * np.exp(-abs(X) * 3.5) + np.exp(-abs(X) * 40) * np.exp(-abs(Y) * 5) * .6) * .5
    dg = (np.exp(-abs(X - Y) * 40) + np.exp(-abs(X + Y) * 40)) * np.exp(-R * 8) * .25
    star = np.clip(core + halo + rays + dg, 0, 1) * edge
    tiles.append(np.dstack([star, core, star]))
    # 11 muzzle star
    a = n01(fnoise(n, n, 2, 6, 80, seed=250))
    spikes = (.45 + .4 * np.abs(np.cos(ang * 2.5)) ** 6)
    mz = np.clip(1 - R / spikes, 0, 1) ** 1.2 * (.6 + .6 * a) * edge
    tiles.append(np.dstack([np.clip(mz, 0, 1)] * 3))
    # 12 ring
    a = n01(fnoise(n, n, 2.2, 4, 120, seed=260))
    ring = np.exp(-((R - .72 + (a - .5) * .12) / .1) ** 2) * (.4 + .8 * a) * edge
    tiles.append(np.dstack([np.clip(ring, 0, 1), np.full_like(R, .8), a]))
    # 13 column splash (base at bottom)
    v = (1 - Y) / 2
    a = n01(fnoise(n, n, 2.0, 4, 200, ax=.5, ay=2.5, seed=270)); b = n01(fnoise(n, n, 1.6, 12, 250, seed=271))
    wid = .25 + .6 * v
    colm = np.clip(1 - abs(X) / wid, 0, 1) * ss(1, .35, v + (a - .5) * .5) * ss(0, .12, v)
    colm = np.clip(colm * 1.8 - (1 - a) * .8 - (1 - b) * .3, 0, 1)
    tiles.append(np.dstack([colm, np.clip(.85 - X * .3, 0, 1), b]))
    # 14 jet segment (tileable-ish along u)
    a = n01(fnoise(n, n, 2.0, 4, 200, ax=4, ay=.7, seed=280))
    jet = np.exp(-(Y / .4) ** 2) * ss(1, .3, abs(X)) * (.45 + .8 * a)
    tiles.append(np.dstack([np.clip(jet, 0, 1), np.clip(.85 - Y * .4, 0, 1), a]))
    # 15 foam patch
    a = n01(fnoise(n, n, 2.2, 4, 200, seed=290)); w = 1 - worley(n, 18, 291)
    fp = np.clip((1 - R) * 1.8 - (1 - a) * .9 - w * .4, 0, 1) * edge
    tiles.append(np.dstack([fp, np.full_like(R, .85), a]))
    out = np.zeros((n * 4, n * 4, 3), np.float32)
    for i, t in enumerate(tiles):
        out[(i // 4) * n:(i // 4 + 1) * n, (i % 4) * n:(i % 4 + 1) * n] = t
    return out
