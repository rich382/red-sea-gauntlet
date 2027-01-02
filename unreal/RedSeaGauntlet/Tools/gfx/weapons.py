# Stylised first-person weapon props for the deck fight. Origin at the grip, +X forward.
import numpy as np
from kit import Kit, rotm, xf
import extras, glb

def rect(x0, z0, x1, z1): return [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]

def B(k, mat, x0, z0, x1, z1, w, y=0, bev=.003):
    k.prism(mat, rect(x0, z0, x1, z1), y - w / 2, y + w / 2, min(bev, w / 3, (x1 - x0) / 3, (z1 - z0) / 3), tile=.15)

def P(k, mat, pts, w, y=0, bev=.004):
    k.prism(mat, pts, y - w / 2, y + w / 2, bev, tile=.15)

def T(k, mat, x0, x1, z, r, r1=None, y=0, seg=16):
    k.cyl(mat, (x0, y, z), (x1, y, z), r, r1, seg, .15)

def ring(k, mat, x, z, r, th, ln, seg=20):
    k.lathe(mat, (x, 0, z), (x + ln, 0, z), [(0, r), (0, r + th), (1, r + th), (1, r), (0, r)], seg, .15)

def guard(k, mat, x0, x1, z0, z1):
    B(k, mat, x0, z0, x1, z0 + .006, .014); B(k, mat, x1 - .007, z0, x1, z1, .014)
    P(k, mat, [(x0 + .022, z1), (x0 + .03, z1), (x0 + .024, z0 + .015), (x0 + .018, z0 + .017)], .007, bev=.001)

def carbine():
    k = Kit(); G, Q, A = 'wpn_metal', 'wpn_poly', 'wpn_tan'
    P(k, G, [(-.06, .045), (.17, .045), (.17, .105), (-.05, .105), (-.06, .095)], .036)          # upper
    P(k, G, [(-.055, .05), (.16, .05), (.16, .0), (.09, .0), (.085, .02), (-.03, .02), (-.055, .03)], .034)
    B(k, G, -.05, .105, .43, .113, .022)
    for i in range(32): B(k, G, -.048 + i * .015, .112, -.04 + i * .015, .118, .024, bev=.001)
    # handguard
    k.lathe(A, (.17, 0, .078), (.43, 0, .078), [(0, .014), (0, .03), (1, .03), (1, .014)], 8, .15)
    for i in range(7):
        for s in (-1, 1): B(k, Q, .19 + i * .034, .072, .212 + i * .034, .084, .004, y=s * .029, bev=.001)
    B(k, Q, .24, .02, .275, .052, .028, bev=.006)   # hand stop
    T(k, G, .43, .56, .078, .010); T(k, G, .45, .48, .078, .015)
    T(k, G, .55, .61, .078, .014, .013)
    for i in range(3): B(k, Q, .565 + i * .014, .073, .573 + i * .014, .083, .029, bev=.001)
    # stock
    T(k, G, -.26, -.06, .075, .016)
    P(k, Q, [(-.31, .0), (-.27, .0), (-.17, .055), (-.15, .06), (-.15, .095), (-.31, .098)], .042, bev=.008)
    B(k, Q, -.325, -.005, -.308, .10, .044, bev=.005)
    # grip, magazine
    P(k, Q, [(-.045, -.085), (-.008, -.09), (.022, .022), (-.02, .022)], .032, bev=.007)
    P(k, Q, [(.095, .01), (.152, .01), (.162, -.08), (.105, -.09)], .025, bev=.004)
    P(k, Q, [(.105, -.088), (.162, -.078), (.182, -.16), (.126, -.175)], .025, bev=.004)
    B(k, G, .06, .06, .11, .08, .004, y=.018, bev=.001)
    B(k, G, -.075, .095, -.05, .104, .05)
    guard(k, G, .02, .09, -.012, .022)
    # red dot sight, axis z=.152
    B(k, G, .05, .118, .10, .128, .026)
    B(k, G, .065, .128, .085, .142, .012, bev=.001)
    ring(k, G, .06, .166, .023, .003, .03, 28)
    B(k, G, .068, .160, .082, .172, .008, y=.029)
    k.blob('wpn_dot', (.085, 0, .166), (.0015, .0014, .0014), 1, 8)
    return k.out(), dict(muzzle=(.62, 0, .078), sight=.166, fore=(.30, 0, .062))

def shotgun():
    k = Kit(); G, Q, W = 'wpn_metal', 'wpn_poly', 'wpn_wood'
    P(k, G, [(-.05, .03), (.16, .03), (.16, .095), (-.02, .098), (-.05, .075)], .042, bev=.006)
    B(k, Q, .05, .06, .12, .082, .004, y=.021, bev=.001)
    T(k, G, .16, .66, .082, .013); T(k, G, .16, .58, .052, .013); T(k, G, .58, .60, .052, .015, .011)
    B(k, G, .53, .05, .55, .085, .03); B(k, G, .16, .094, .65, .099, .008, bev=.001)
    k.blob('wpn_brass', (.645, 0, .103), (.007, .007, .007), 1, 8)
    k.lathe(W, (.25, 0, .055), (.43, 0, .055), [(0, .012), (0, .022), (.05, .027)] + sum([[(.1 + i * .1, .027), (.14 + i * .1, .025)] for i in range(8)], []) + [(.95, .027), (1, .022), (1, .012)], 16, .15)
    P(k, W, [(-.07, -.07), (-.03, -.085), (.02, .035), (-.04, .04)], .034, bev=.008)
    P(k, W, [(-.33, -.06), (-.31, -.06), (-.04, .02), (-.04, .075), (-.12, .06), (-.33, .06)], .042, bev=.01)
    B(k, Q, -.345, -.06, -.328, .062, .044, bev=.005)
    guard(k, G, .015, .085, -.005, .032)
    for i in range(4):
        k.cyl('wpn_red', (.03 + i * .026, -.03, .035), (.03 + i * .026, -.03, .09), .011, seg=10)
        k.cyl('wpn_brass', (.03 + i * .026, -.03, .03), (.03 + i * .026, -.03, .042), .0115, seg=10)
    return k.out(), dict(muzzle=(.67, 0, .082), sight=.108, fore=(.34, 0, .045))

def pistol():
    k = Kit(); G, Q = 'wpn_metal', 'wpn_poly'
    B(k, G, -.045, .045, .15, .078, .028, bev=.004)
    for i in range(6): B(k, Q, -.035 + i * .006, .05, -.032 + i * .006, .072, .0295, bev=.0005)
    B(k, Q, -.04, .028, .14, .046, .026)
    P(k, Q, [(-.05, -.075), (-.005, -.08), (.022, .03), (-.035, .032)], .03, bev=.006)
    T(k, G, .15, .153, .062, .007)
    guard(k, Q, .015, .07, .0, .03)
    B(k, G, .135, .078, .143, .085, .004, bev=.0005)
    for s in (-1, 1): B(k, G, -.04, .078, -.03, .085, .006, y=s * .006, bev=.0005)
    return k.out(), dict(muzzle=(.16, 0, .062), sight=.086, fore=None)

def textures():
    S = 256; n = extras.fnoise(S, S, 1.8, 4, 120, seed=301); f = extras.fnoise(S, S, 1.0, 30, 128, seed=302)
    g = extras.fnoise(S, S, 1.6, 3, 120, ax=8, ay=.3, seed=303); g = g.T
    def mk(c, var, rough, metal, h):
        A = np.ones((S, S, 3)) * c * (1 + var)[..., None]
        return A, np.dstack([np.ones((S, S)), np.clip(rough + .06 * n, 0, 1), np.full((S, S), metal)]), extras.to_normal(h, .6)
    return {'wpn_metal': mk((.20, .20, .21), .08 * n + .05 * f, .42, .8, .3 * f),
            'wpn_poly': mk((.075, .075, .08), .1 * n + .08 * f, .6, 0, .5 * f),
            'wpn_tan': mk((.36, .30, .22), .08 * n + .05 * f, .55, .2, .3 * f),
            'wpn_wood': mk((.40, .21, .10), .18 * g, .4, 0, .3 * g)}

CONST = {'wpn_dot': dict(kind='glow', color=[30, .5, .3]), 'wpn_brass': dict(kind='const', color=[.7, .5, .2], rough=.35, metal=1),
         'wpn_red': dict(kind='const', color=[.5, .03, .02], rough=.5, metal=0)}
