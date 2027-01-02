# Deck-combat arena: geometry, textures and the collision layout shared with the game code.
# Meters, Unreal axes. Deck floor at z = 0, bow toward +X.
import os, sys
import numpy as np
import extras, glb
from extras import fnoise, ss, mix, to_normal
from kit import Kit, rotm, xf, nrm

X0, X1, HW = -28.0, 28.0, 10.0     # playable deck
FREEBOARD = 6.0

# ---- layout: (kind, cx, cy, sx, sy, h, variant) ----
L = []
def cont(x, y, along='x', stack=1, v=0, long=False):
    ln = 12.0 if long else 6.0
    sx, sy = (ln, 2.44) if along == 'x' else (2.44, ln)
    L.append(('cont', x, y, sx, sy, 2.6 * stack, v))
def crate(x, y, sx=1.4, sy=1.4, h=1.15, v=0): L.append(('crate', x, y, sx, sy, h, v))
def bags(x, y, sx, sy): L.append(('bags', x, y, sx, sy, 1.1, 0))
def drums(x, y, v=0): L.append(('drums', x, y, 1.4, 1.4, 1.1, v))
def reel(x, y): L.append(('reel', x, y, 1.6, 1.4, 1.5, 0))
def mast(x, y): L.append(('mast', x, y, 2.4, 2.4, 9.0, 0))

# crew shelter
bags(-21.5, -5.6, .8, 4.4); bags(-21.5, 0, .8, 3.6); bags(-21.5, 5.6, .8, 4.4)
# aft section
cont(-14.5, -5.2, 'x', 1, 1); cont(-13.0, 5.4, 'x', 2, 0)
crate(-17.5, 0.6, 1.3, 2.2, 1.15); drums(-11.0, -0.8, 0); crate(-7.6, 2.6, 1.6, 1.6, 1.6, 1)
crate(-18.5, 8.6, 1.4, 1.4, 1.15, 2)
# mid
mast(-3.5, 0.0)
cont(-2.0, -6.0, 'x', 2, 2); cont(3.0, 5.8, 'y', 1, 3)
crate(1.5, -1.8, 1.4, 1.4, 1.15, 1); crate(1.5, -0.4, 1.4, 1.4, 1.15, 0)
reel(-7.0, -2.6); drums(6.5, 1.2, 1); crate(-7.5, 6.5, 2.0, 1.3, 1.15, 2)
# forward
cont(11.0, -5.0, 'y', 1, 5); cont(14.0, 5.2, 'x', 2, 6); cont(15.6, -0.9, 'x', 1, 4)
crate(7.4, -8.4, 1.6, 1.4, 1.15); reel(20.3, 1.9); drums(17.5, -6.5, 2)
cont(23.0, -3.6, 'x', 2, 7); crate(23.0, 5.2, 1.4, 2.4, 1.2, 1); crate(25.0, 1.0, 1.5, 1.5, 1.6, 0)
drums(21.5, 8.3, 0); crate(7.5, 8.5, 1.4, 1.4, 1.15, 2)

PLAYER = (-23.6, 0.0)
CREW = [(-26.6, -6.4), (-26.8, -3.2), (-26.8, 3.4), (-26.6, 6.6)]
GUARDS = [(-22.4, -5.4), (-22.4, 5.4), (-22.4, 1.0)]
SPAWN = [(-9.0, -9.3), (-6.0, 9.3), (4.0, -9.3), (10.0, 9.3), (15.0, -9.3), (19.5, 9.3), (22.0, -9.3), (26.5, 9.3), (0.5, 9.3), (26.5, -9.3)]
MEDKIT = [(-25.5, 0.0), (5.0, -3.5), (19.0, -2.5)]

# ---------------- textures ----------------
def paint(c, seed, S=1024, rust=.5, rough=.55, metal=.1, plates=0, streak=0, grit=.05):
    n = fnoise(S, S, 2.2, 2, 300, seed=seed); f = fnoise(S, S, 1.2, 40, 500, seed=seed + 1)
    st = fnoise(S, S, 1.8, 4, 400, ax=.15, ay=6, seed=seed + 2)
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    C = np.ones((S, S, 3), np.float32) * c * (1 + .07 * n + grit * f)[..., None]
    h = n * 1.5 + f * .25; ao = np.ones((S, S), np.float32)
    if plates:
        row = np.floor(yy * plates); u = (xx * plates / 2 + (row % 2) * .5) % 1; v = (yy * plates) % 1
        d = np.minimum(np.minimum(u, 1 - u) * 2, np.minimum(v, 1 - v)) / plates
        seam = np.exp(-(d / .0025) ** 2); h = h - seam * 2; ao -= seam * .3; C *= (1 - .3 * seam)[..., None]
        tone = np.sin(row * 12.9 + np.floor(xx * plates / 2 + (row % 2) * .5) * 7.1) * .04
        C *= (1 + tone)[..., None]
    if streak: C *= (1 - streak * np.clip(st, 0, 3) * .5)[..., None]
    R = np.clip((n * .7 + f * .35 + (st * .5 if streak else 0) - (2.1 - rust * 1.2)) * 2.5, 0, 1)
    C = mix(C, (.36, .19, .10), R * .75); h = h + R * .8
    return C, np.dstack([ao, np.clip(rough + .07 * n + .3 * R, 0, 1), metal * (1 - R) * np.ones((S, S))]), to_normal(h, .8)

def wood(c, seed, S=512, frame=True):
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S
    g = fnoise(S, S, 1.8, 3, 250, ax=10, ay=.5, seed=seed)
    pl = np.floor(yy * 8); v = (yy * 8) % 1; gap = np.exp(-(np.minimum(v, 1 - v) / .03) ** 2)
    tone = 1 + .1 * np.sin(pl * 5.3)
    C = np.ones((S, S, 3), np.float32) * c * ((1 + .14 * g) * tone * (1 - .6 * gap))[..., None]
    h = g * .4 - gap * 3
    if frame:
        e = np.minimum(np.minimum(xx, 1 - xx), np.minimum(yy, 1 - yy))
        dg = np.abs(xx - yy) / 1.41
        fr = (e < .11) | (dg < .05)
        g2 = g.T
        C2 = np.ones((S, S, 3), np.float32) * c * 1.1 * (1 + .14 * g2)[..., None]
        C = np.where(fr[..., None], C2, C * .85); h = np.where(fr, 4 + g2 * .4, h)
        edge = np.exp(-((e - .11) / .006) ** 2) + np.exp(-((dg - .05) / .006) ** 2) * (e > .11)
        C *= (1 - .5 * np.clip(edge, 0, 1))[..., None]
    n = fnoise(S, S, 2.2, 2, 100, seed=seed + 1)
    C *= (1 + .08 * n)[..., None]
    return C, np.dstack([np.clip(.7 + .3 * (h > -1), 0, 1), np.full((S, S), .8), np.zeros((S, S))]), to_normal(h, .7)

def cloth(c, seed, S=256):
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)
    w = np.sin(xx * 1.6) * np.sin(yy * 1.6); n = fnoise(S, S, 2.2, 2, 100, seed=seed)
    C = np.ones((S, S, 3), np.float32) * c * (1 + .1 * n + .06 * w)[..., None]
    return C, np.dstack([np.ones((S, S)), np.full((S, S), .95), np.zeros((S, S))]), to_normal(w * .5 + n, .8)

def deck_tex():
    A, O, N = paint((.33, .36, .34), 400, 1024, rust=.45, rough=.7, plates=4, grit=.08)
    n = fnoise(1024, 1024, 2.6, 1, 60, seed=410)
    wet = ss(.6, 1.4, n)
    A = A * (1 - .25 * wet)[..., None]; O[..., 1] = O[..., 1] * (1 - wet) + .22 * wet
    return A, O, N

def textures():
    return {'dk_floor': deck_tex(),
            'dk_white': paint((.80, .80, .77), 420, rust=.35, rough=.5, plates=2, streak=.12),
            'dk_hull': paint((.13, .19, .30), 430, 512, rust=.5, plates=2, streak=.2),
            'dk_grey': paint((.40, .42, .43), 440, 512, rust=.4, rough=.5, metal=.3),
            'dk_yellow': paint((.80, .58, .12), 450, 512, rust=.4, rough=.5),
            'dk_red': paint((.55, .12, .08), 460, 512, rust=.4, rough=.45, metal=.2),
            'dk_blue': paint((.12, .27, .45), 470, 512, rust=.4, rough=.45, metal=.2),
            'dk_green': paint((.22, .30, .20), 480, 512, rust=.3, rough=.6),
            'dk_wood': wood((.55, .40, .25), 490),
            'dk_wood2': wood((.45, .36, .26), 495),
            'dk_plank': wood((.50, .38, .25), 497, frame=False),
            'dk_bag': cloth((.55, .48, .35), 500),
            'dk_rope': cloth((.62, .52, .36), 505)}

CONST = {'dk_glass': dict(kind='const', color=[.02, .03, .04], rough=.08, metal=.6),
         'dk_dark': dict(kind='const', color=[.03, .03, .03], rough=.6, metal=.2),
         'dk_orange': dict(kind='const', color=[.8, .22, .02], rough=.5, metal=0),
         'dk_lamp': dict(kind='glow', color=[6, 5, 3.5]),
         'dk_cross': dict(kind='glow', color=[.3, 4, .8]),
         'dk_medw': dict(kind='const', color=[.8, .8, .8], rough=.5, metal=0)}

# ---------------- props ----------------
def container(k, x, y, z, along, v, ln):
    m = extras.box((0, 0, 0), (ln, 2.44, 2.59), v % 8)
    R = rotm((0, 0, 1), 90 if along == 'y' else 0) @ rotm((0, 0, 1), 180 if v % 2 else 0)
    k.add('cargo', xf(m, R, (x, y, z)))
    sub = Kit()
    # raised corner posts, rails and corrugation ribs for depth
    hx, hy, hz = ln / 2, 1.22, 2.59
    for sx in (-1, 1):
        for sy in (-1, 1): sub.cbox('dk_grey', (sx * (hx - .05), sy * (hy - .05), hz / 2), (.14, .14, hz))
    for sy in (-1, 1):
        for zz in (.06, hz - .05): sub.cbox('dk_grey', (0, sy * hy, zz), (ln, .05, .1))
    for sx in (-1, 1):
        for zz in (.06, hz - .05): sub.cbox('dk_grey', (sx * hx, 0, zz), (.05, 2.44, .1))
        for yy in (-.85, -.3, .3, .85): sub.cyl('dk_grey', (sx * (hx + .03), yy, .1), (sx * (hx + .03), yy, hz - .1), .018, seg=6, caps=False)
    for mat, mm in sub.out(): k.add(mat, xf(mm, R, (x, y, z)))

def crate_g(k, x, y, sx, sy, h, v):
    if v == 2:
        k.box('dk_green', (x - sx / 2, y - sy / 2, 0), (x + sx / 2, y + sy / 2, h - .08), tile=1.5)
        k.box('dk_green', (x - sx / 2 - .03, y - sy / 2 - .03, h - .1), (x + sx / 2 + .03, y + sy / 2 + .03, h), tile=1.5, bottom=True)
        for s in (-1, 1):
            k.box('dk_grey', (x + s * sx * .3 - .04, y - sy / 2 - .02, 0), (x + s * sx * .3 + .04, y + sy / 2 + .02, h - .1), tile=1)
        return
    mat = 'dk_wood' if v == 0 else 'dk_wood2'
    nx, ny = max(1, round(sx / 1.3)), max(1, round(sy / 1.3)); nz = 2 if h > 1.4 else 1
    for i in range(nx):
        for j in range(ny):
            for l in range(nz):
                a, b, c = sx / nx, sy / ny, h / nz; e = .015
                k.box(mat, (x - sx / 2 + i * a + e, y - sy / 2 + j * b + e, l * c), (x - sx / 2 + (i + 1) * a - e, y - sy / 2 + (j + 1) * b - e, (l + 1) * c - .005), uv=(0, 0, 1, 1))

def bags_g(k, x, y, sx, sy, rng):
    along = sx > sy; ln = max(sx, sy); n = int(round(ln / .6)); bl = ln / n
    for row in range(6):
        off = .5 * (row % 2)
        for i in range(n + (row % 2)):
            t0 = max(0, (i - off) * bl); t1 = min(ln, (i + 1 - off) * bl)
            if t1 - t0 < .1: continue
            c = (t0 + t1) / 2 - ln / 2; th = .78 - row * .05
            for s in ((-.5, .5) if row < 4 else (0,)):
                w = th / 2 + .06 if row < 4 else th
                o = s * th / 2 + rng.uniform(-.02, .02)
                size = (t1 - t0 + .08, w, .24) if along else (w, t1 - t0 + .08, .24)
                pos = (x + c, y + o, .1 + row * .18) if along else (x + o, y + c, .1 + row * .18)
                k.blob('dk_bag', pos, size, .55, 10, rotm((0, 0, 1), rng.uniform(-5, 5)))

def drums_g(k, x, y, v):
    mats = ['dk_red', 'dk_blue', 'dk_yellow', 'dk_green']
    for i, (a, b) in enumerate(((-.36, -.36), (.36, -.36), (-.36, .36), (.36, .36))):
        if i == 3 and v == 1: continue
        h = 1.0 + .05 * ((i + v) % 3)
        prof = [(0, .3), (.02, .32), (.32, .32), (.34, .335), (.36, .32), (.64, .32), (.66, .335), (.68, .32), (.98, .32), (1, .33), (1, .3), (.98, .3), (.98, 0)]
        k.lathe(mats[(v + i) % 4], (x + a, y + b, 0), (x + a, y + b, h), prof, 18, 1.0)

def reel_g(k, x, y):
    r = .75
    for s in (-1, 1): k.cyl('dk_plank', (x, y + s * .6, r), (x, y + s * .7, r), r, seg=24, tile=1.2)
    k.lathe('dk_rope', (x, y - .6, r), (x, y + .6, r), [(i / 24, .5 + .02 * (i % 2)) for i in range(25)], 20, .4)
    for s in (-1, 1): k.box('dk_plank', (x + s * .5 - .1, y - .7, 0), (x + s * .5 + .1, y + .7, .15), tile=1)

def mast_g(k, x, y):
    k.cyl('dk_white', (x, y, 0), (x, y, 1.2), 1.25, 1.2, 24, 2)
    k.cyl('dk_white', (x, y, 1.2), (x, y, 11), .9, .7, 24, 2)
    k.cyl('dk_yellow', (x, y, 1.2), (x, y, 1.5), .93, .92, 24, 1)
    k.cyl('dk_white', (x, y, 11), (x, y, 11.4), 1.8, 1.8, 24, 2)
    k.box('dk_white', (x - 1.6, y - 1.1, 11.4), (x + 1.4, y + 1.1, 13.8), tile=2)
    k.box('dk_glass', (x + 1.4, y - .8, 12.4), (x + 1.43, y + .8, 13.4))
    k.prism('dk_white', [(0, 0), (1.2, 0), (.5, 5), (-.3, 5)], -.3, .3, .05, 2, t=(x - 1.2, y, 13.8))
    tip = (x + 17, y + 1.5, 17)
    k.cyl('dk_white', (x + 1.2, y, 12.2), tip, .55, .3, 12, 2)
    k.cyl('dk_dark', (x - .9, y, 18.6), tip, .04, seg=5, caps=False)
    k.cyl('dk_dark', tip, (tip[0], tip[1], 9), .03, seg=5, caps=False)
    k.box('dk_yellow', (tip[0] - .25, tip[1] - .2, 8.4), (tip[0] + .25, tip[1] + .2, 9.0))
    for i in range(30): k.box('dk_grey', (x - .95, y - .25, 1.6 + i * .31), (x - .9, y + .25, 1.63 + i * .31))
    for s in (-1, 1): k.box('dk_grey', (x - .96, y + s * .25 - .02, 1.2), (x - .88, y + s * .25 + .02, 11))

def rail(k, a, b, z=0, h=1.1, mat='dk_white', step=2.0):
    a, b = np.array([a[0], a[1], z], float), np.array([b[0], b[1], z], float)
    n = max(1, int(round(np.linalg.norm(b - a) / step)))
    for i in range(n + 1):
        p = a + (b - a) * i / n; k.cyl(mat, p, p + [0, 0, h], .03, seg=6, caps=False)
    for f, r in ((1, .035), (.66, .02), (.33, .02)): k.cyl(mat, a + [0, 0, h * f], b + [0, 0, h * f], r, seg=6, caps=False)

def door(k, x, y, z=0):
    k.box('dk_grey', (x, y - .55, z + .1), (x + .06, y + .55, z + 2.2), tile=1.5)
    k.box('dk_white', (x + .06, y - .45, z + .2), (x + .1, y + .45, z + 2.1), tile=1.5)
    k.cyl('dk_glass', (x + .1, y, z + 1.6), (x + .12, y, z + 1.6), .15, seg=14)
    k.cyl('dk_red', (x + .12, y, z + 1.05), (x + .16, y, z + 1.05), .14, seg=12)

def window(k, x, y, z, w=1.0, h=.8):
    k.box('dk_grey', (x, y - w / 2 - .06, z - .06), (x + .04, y + w / 2 + .06, z + h + .06))
    k.box('dk_glass', (x + .04, y - w / 2, z), (x + .06, y + w / 2, z + h))

def side_window(k, x, y, z, s):
    k.box('dk_glass', (x - .4, min(y, y + s * .05), z), (x + .4, max(y, y + s * .05), z + .8))

def house(k):
    xf0 = X0 - .2
    levels = [(0, 8.6), (3.2, 8.0), (6.2, 7.4), (9.2, 7.0)]
    for i, (z, w) in enumerate(levels):
        fx = xf0 - (0 if i == 0 else .6 * i)
        k.box('dk_white', (fx - 14, -w, z), (fx, w, z + 3.2), tile=4)
        k.box('dk_white', (fx - 14.2, -w - .5, z + 3.05), (fx + .5, w + .5, z + 3.25), tile=4, bottom=True)
        for yy in np.arange(-w + 1.2, w - 1, 1.8):
            if i == 0 and (abs(yy) < 1.5 or abs(abs(yy) - 5) < 1.2): continue
            window(k, fx, yy, z + 1.3)
        for s in (-1, 1):
            for xx in np.arange(fx - 12, fx - 1, 2.2): side_window(k, xx, s * w, z + 1.3, s)
        if i < 3: rail(k, (fx + .45, -w - .4), (fx + .45, w + .4), z + 3.25, 1.0, step=2.5)
    door(k, xf0, 0); door(k, xf0, -5); door(k, xf0, 5)
    for yy in (-5, 0, 5):
        k.box('dk_grey', (xf0, yy - .15, 2.4), (xf0 + .15, yy + .15, 2.6)); k.box('dk_lamp', (xf0 + .1, yy - .1, 2.43), (xf0 + .17, yy + .1, 2.57))
    # bridge with wings
    z = 12.4; fx = xf0 - 1.8
    k.box('dk_white', (fx - 7, -10.8, z), (fx + .6, 10.8, z + .3), tile=4, bottom=True)
    k.box('dk_white', (fx - 6, -7.5, z + .3), (fx + .4, 7.5, z + 1.3), tile=4)
    k.box('dk_glass', (fx - 5.9, -7.4, z + 1.3), (fx + .5, 7.4, z + 2.5))
    for yy in np.arange(-7.4, 7.5, 1.48): k.box('dk_white', (fx + .4, yy - .06, z + 1.3), (fx + .56, yy + .06, z + 2.5))
    k.box('dk_white', (fx - 6.3, -7.8, z + 2.5), (fx + 1.0, 7.8, z + 2.8), tile=4, bottom=True)
    for s in (-1, 1): rail(k, (fx + .5, s * 7.6), (fx + .5, s * 10.7), z + .3, 1.0)
    k.cyl('dk_white', (fx - 3, 0, z + 2.8), (fx - 3, 0, z + 9), .3, .15, 10, 2)
    k.box('dk_white', (fx - 3.1, -3, z + 6.5), (fx - 2.9, 3, z + 6.7), bottom=True)
    k.box('dk_dark', (fx - 3.2, -2, z + 7.6), (fx - 2.8, 2, z + 7.8), bottom=True)
    for s in (-1, 1): k.blob('dk_white', (fx - 4.5, s * 4, z + 3.6), (1.6, 1.6, 1.6), 1, 14)
    # funnel
    k.box('dk_hull', (xf0 - 16, -2.5, 6), (xf0 - 10.5, 2.5, 20), tile=4)
    k.box('dk_yellow', (xf0 - 16.05, -2.55, 16.5), (xf0 - 10.45, 2.55, 18), tile=4)
    k.box('dk_dark', (xf0 - 16.05, -2.55, 19), (xf0 - 10.45, 2.55, 20.5))
    # lifeboats
    for s in (-1, 1):
        k.blob('dk_orange', (xf0 - 8, s * 9.4, 4.6), (7, 2.4, 2.2), .7, 16)
        k.blob('dk_white', (xf0 - 8, s * 9.4, 5.4), (4.5, 1.8, 1.2), .7, 12)
        for d in (-2.5, 2.5): k.cyl('dk_white', (xf0 - 8 + d, s * 8, 3.2), (xf0 - 8 + d, s * 9.6, 7), .15, seg=8)

def hull(k):
    W = HW + .3; xa, xb = X0 - 22, X1 + 2
    k.box('dk_floor', (xa, -W, -FREEBOARD - 2), (xb, W, 0), tile=6, skip='abcd')
    k.box('dk_hull', (xa, -W, -FREEBOARD - 2), (xb, W, 0), tile=6, skip='tc')
    # bow
    bz = 2.6; pts = [(xb, W)]
    for t in np.linspace(0, 1, 13)[1:]: pts.append((xb + 24 * t, W * np.sqrt(max(0, 1 - t ** 2.2)) ))
    for s in (-1, 1):
        for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]):
            d = np.array([x1 - x0, s * (y1 - y0), 0]); n = nrm([abs(d[1]), s * d[0], 0])
            k.quad('dk_hull', (x0, s * y0, -FREEBOARD - 2), d, (0, 0, FREEBOARD + 2 + bz + 1.0), n, tile=6)
            k.quad('dk_white', (x0, s * y0 * .99, bz), d, (0, 0, 1.0), -n, tile=4)
    P = [(x, y, bz) for x, y in pts] + [(x, -y, bz) for x, y in pts[-2::-1]]
    P = np.array(P); F = np.array([(0, i, i + 1) for i in range(1, len(P) - 1)])
    k.add('dk_floor', dict(p=P, n=np.tile([0, 0, 1.], (len(P), 1)), uv=P[:, :2] / 6, f=F))
    k.box('dk_white', (xb, -W, 0), (xb + .2, W, bz + 1.0), tile=4)
    k.box('dk_grey', (xb - .08, -1, 0), (xb, 1, 2.1))
    # breakwater, windlass, foremast
    for s in (-1, 1):
        k.cyl('dk_green', (xb + 8, s * 2, bz + .8), (xb + 8, s * 4.5, bz + .8), .7, seg=16)
        k.box('dk_green', (xb + 7, s * 3.2 - 1.6, bz), (xb + 9, s * 3.2 + 1.6, bz + .5))
    k.cyl('dk_white', (xb + 15, 0, bz), (xb + 15, 0, bz + 12), .4, .2, 12, 2)
    k.box('dk_white', (xb + 14.8, -1.8, bz + 9), (xb + 15.2, 1.8, bz + 9.3), bottom=True)
    k.blob('dk_lamp', (xb + 15, 0, bz + 12.2), (.4, .4, .4), 1, 8)
    # bulwark toe board + rails, with gaps at boarding points
    gaps = [(sx, np.sign(sy)) for sx, sy in SPAWN]
    for s in (-1, 1):
        k.box('dk_hull', (xa, s * W - .06, 0), (xb, s * W + .06, .25), tile=4)
        cuts = sorted(g for g, sg in gaps if sg == s); cur = xa
        for g in cuts + [xb + 1]:
            end = min(xb, g - 1.0)
            if end - cur > .5: rail(k, (cur, s * (W - .05)), (end, s * (W - .05)))
            cur = g + 1.0
        for g in cuts:
            for d in (-.35, .35):
                k.cyl('dk_rope', (g + d, s * (W + .08), -FREEBOARD), (g + d, s * (W + .08), .9), .025, seg=6, caps=False)
                k.cyl('dk_grey', (g + d, s * (W + .08), .9), (g + d, s * (W - .3), .9), .03, seg=6)
                k.cyl('dk_grey', (g + d, s * (W - .3), .9), (g + d, s * (W - .3), .1), .03, seg=6)
            for zz in np.arange(-FREEBOARD + .5, .8, .35): k.cyl('dk_plank', (g - .35, s * (W + .08), zz), (g + .35, s * (W + .08), zz), .025, seg=6, caps=False)
    # painted walkway lines and bollards
    for s in (-1, 1):
        for xx in np.arange(X0, X1, 2.0): k.quad('dk_yellow', (xx, s * 8.0 - .06, .006), (1.3, 0, 0), (0, .12, 0), (0, 0, 1), tile=1)
    k.quad('dk_yellow', (-20.6, -HW, .006), (.15, 0, 0), (0, 2 * HW, 0), (0, 0, 1), tile=1)
    for xx in (-16, 0, 12):
        for s in (-1, 1):
            if any(abs(xx - g) < 2 and sg == s for g, sg in gaps): continue
            for d in (-.4, .4): k.lathe('dk_dark', (xx + d, s * (HW + .05), 0), (xx + d, s * (HW + .05), .55), [(0, .16), (.85, .14), (.9, .2), (1, .2), (1, 0)], 12)

def build():
    k = Kit(); rng = np.random.default_rng(5)
    hull(k); house(k)
    for kind, x, y, sx, sy, h, v in L:
        if kind == 'cont':
            for i in range(int(round(h / 2.6))): container(k, x, y, i * 2.6, 'x' if sx > sy else 'y', v + i * 3, max(sx, sy))
        elif kind == 'crate': crate_g(k, x, y, sx, sy, h, v)
        elif kind == 'bags': bags_g(k, x, y, sx, sy, rng)
        elif kind == 'drums': drums_g(k, x, y, v)
        elif kind == 'reel': reel_g(k, x, y)
        elif kind == 'mast': mast_g(k, x, y)
    return k.out()

def medkit():
    k = Kit()
    k.prism('dk_medw', [(-.25, 0), (.25, 0), (.25, .3), (-.25, .3)], -.15, .15, .03)
    k.box('dk_dark', (-.1, -.02, .3), (.1, .02, .35))
    for s in (-1, 1):
        y0, y1 = sorted((s * .15, s * .165))
        k.box('dk_cross', (-.1, y0, .12), (.1, y1, .18), bottom=True); k.box('dk_cross', (-.03, y0, .05), (.03, y1, .25), bottom=True)
    k.box('dk_cross', (-.1, -.03, .3), (.1, .03, .305))
    return k.out()

def header():
    f = lambda v: '%.1ff' % (v * 100)
    pts = lambda name, P: 'static const float %s[%d][2] = { %s };\n' % (name, len(P), ', '.join('{%s, %s}' % (f(a), f(b)) for a, b in P))
    s = '#pragma once\n// Generated by Tools/gfx/deck.py. Centimetres, deck-local.\nnamespace Deck {\n'
    s += 'constexpr float MinX = %s, MaxX = %s, HalfW = %s, Freeboard = %s;\n' % (f(X0), f(X1), f(HW), f(FREEBOARD))
    s += 'constexpr int NumBoxes = %d, NumCrew = %d, NumGuards = %d, NumSpawns = %d, NumKits = %d;\n' % (len(L), len(CREW), len(GUARDS), len(SPAWN), len(MEDKIT))
    s += 'static const float Boxes[NumBoxes][5] = {\n' + ''.join('\t{%s, %s, %s, %s, %s},\n' % (f(x - sx / 2), f(y - sy / 2), f(x + sx / 2), f(y + sy / 2), f(h)) for _, x, y, sx, sy, h, _ in L) + '};\n'
    s += pts('Start', [PLAYER]) + pts('CrewAt', CREW) + pts('GuardAt', GUARDS) + pts('SpawnAt', SPAWN) + pts('KitAt', MEDKIT) + '}\n'
    return s
