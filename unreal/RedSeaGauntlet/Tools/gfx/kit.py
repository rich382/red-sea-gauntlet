# Geometry helpers for the deck-combat assets. Meters, Unreal axes (X fwd, Y right, Z up).
import numpy as np
import glb

def nrm(v):
    v = np.asarray(v, float); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)

def fixw(m):
    p, f, n = m['p'], m['f'], m['n']
    c = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
    bad = (c * n[f].sum(1)).sum(1) > 0
    f = f.copy(); f[bad] = f[bad][:, ::-1]; m['f'] = f
    return m

def rotm(axis, deg):
    a = nrm(axis); t = np.radians(deg)
    K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + np.sin(t) * K + (1 - np.cos(t)) * K @ K

def xf(m, R=None, t=(0, 0, 0), s=1.0):
    R = np.eye(3) if R is None else R
    return dict(p=(m['p'] * s) @ R.T + np.asarray(t, float), n=m['n'] @ R.T, uv=m['uv'], f=m['f'])

class Kit:
    def __init__(s): s.P = {}; s.k = 0
    def add(s, mat, m): s.P.setdefault(mat, []).append(m); return m
    def out(s): return [(k, fixw(glb.merge(v))) for k, v in s.P.items() if v]

    def quad(s, mat, o, r, u, n, uv=None, tile=2.0):
        o, r, u, n = (np.asarray(a, float) for a in (o, r, u, n))
        P = np.array([o, o + r, o + r + u, o + u])
        if uv is None:
            s.k += 1; off = (s.k * .37) % 1
            a, b = np.linalg.norm(r) / tile, np.linalg.norm(u) / tile
            UV = np.array([(0, b), (a, b), (a, 0), (0, 0)]) + off
        else:
            u0, v0, u1, v1 = uv; UV = np.array([(u0, v1), (u1, v1), (u1, v0), (u0, v0)], float)
        return s.add(mat, dict(p=P, n=np.tile(n, (4, 1)), uv=UV, f=np.array([(0, 1, 2), (0, 2, 3)])))

    def box(s, mat, lo, hi, tile=2.0, bottom=False, uv=None, skip=''):
        x0, y0, z0 = lo; x1, y1, z1 = hi; X, Y, Z = (x1 - x0, 0, 0), (0, y1 - y0, 0), (0, 0, z1 - z0)
        F = {'a': ((x0, y1, z0), X, Z, (0, 1, 0)), 'b': ((x1, y0, z0), (-X[0], 0, 0), Z, (0, -1, 0)),
             'c': ((x1, y1, z0), (0, -Y[1], 0), Z, (1, 0, 0)), 'd': ((x0, y0, z0), Y, Z, (-1, 0, 0)),
             't': ((x0, y0, z1), X, Y, (0, 0, 1)), 'u': ((x0, y0, z0), X, Y, (0, 0, -1))}
        for k, (o, r, u, n) in F.items():
            if k in skip or (k == 'u' and not bottom): continue
            s.quad(mat, o, r, u, n, uv, tile)

    def cbox(s, mat, c, size, **kw):
        c = np.asarray(c, float); h = np.asarray(size, float) / 2; s.box(mat, c - h, c + h, **kw)

    def lathe(s, mat, a, b, prof, seg=16, tile=1.0):
        a = np.asarray(a, float); b = np.asarray(b, float); ax = b - a; L = np.linalg.norm(ax); ax = ax / L
        u = nrm(np.cross(ax, [0, 0, 1] if abs(ax[2]) < .9 else [1, 0, 0])); v = np.cross(ax, u)
        th = np.linspace(0, 2 * np.pi, seg + 1); rad = np.outer(np.cos(th), u) + np.outer(np.sin(th), v)
        P, N, UV, F = [], [], [], []; base = 0
        for (t0, r0), (t1, r1) in zip(prof[:-1], prof[1:]):
            dl = (t1 - t0) * L; dr = r1 - r0
            if abs(dl) < 1e-9 and abs(dr) < 1e-9: continue
            q = nrm(np.array([dl, -dr])); nn = rad * q[0] + ax * q[1]
            circ = 2 * np.pi * max(r0, r1) / tile
            for t, r in ((t0, r0), (t1, r1)):
                P.append(a + ax * t * L + rad * r); N.append(nn)
                UV.append(np.c_[th / 6.2832 * circ, np.full(seg + 1, (t * L + (r if abs(dl) < 1e-9 else 0)) / tile)])
            k = np.arange(seg) + base
            F += [np.c_[k, k + 1, k + seg + 1], np.c_[k + 1, k + seg + 2, k + seg + 1]]; base += 2 * (seg + 1)
        return s.add(mat, dict(p=np.concatenate(P), n=np.concatenate(N), uv=np.concatenate(UV), f=np.concatenate(F)))

    def cyl(s, mat, a, b, r0, r1=None, seg=16, tile=1.0, caps=True):
        r1 = r0 if r1 is None else r1
        return s.lathe(mat, a, b, ([(0, 0)] if caps else []) + [(0, r0), (1, r1)] + ([(1, 0)] if caps else []), seg, tile)

    def prism(s, mat, poly, y0, y1, bev=0.0, tile=.3, R=None, t=(0, 0, 0)):
        """Extrude a convex (x,z) polygon along Y, with optional bevel."""
        q = np.asarray(poly, float); c = q.mean(0)
        area = np.sum(q[:, 0] * np.roll(q[:, 1], -1) - np.roll(q[:, 0], -1) * q[:, 1])
        if area < 0: q = q[::-1]
        n = len(q); e = np.roll(q, -1, 0) - q; en = nrm(np.c_[e[:, 1], -e[:, 0]])
        vn = nrm(en + np.roll(en, 1, 0))
        inner = q - vn * bev * 1.2 if bev > 0 else q
        P, N, F = [], [], []
        def tri(pts, nn):
            b = len(P); P.extend(pts); N.extend([nn] * len(pts))
            for i in range(1, len(pts) - 1): F.append((b, b + i, b + i + 1))
        w = lambda pt, y: (pt[0], y, pt[1])
        ya, yb = y0 + bev, y1 - bev
        tri([w(p, y0) for p in inner], (0, -1, 0)); tri([w(p, y1) for p in inner], (0, 1, 0))
        for i in range(n):
            j = (i + 1) % n; nn = np.array([en[i, 0], 0, en[i, 1]])
            tri([w(q[i], ya), w(q[j], ya), w(q[j], yb), w(q[i], yb)], nn)
            if bev > 0:
                tri([w(inner[i], y0), w(inner[j], y0), w(q[j], ya), w(q[i], ya)], nrm(nn + [0, -1, 0]))
                tri([w(inner[i], y1), w(inner[j], y1), w(q[j], yb), w(q[i], yb)], nrm(nn + [0, 1, 0]))
        P = np.array(P); N = np.array(N, float)
        UV = np.c_[P[:, 0] + P[:, 1] * .7, -P[:, 2] + P[:, 1] * .5] / tile
        return s.add(mat, xf(dict(p=P, n=N, uv=UV, f=np.array(F)), R, t))

    def blob(s, mat, c, size, e=.5, seg=12, R=None, tile=.5):
        th = np.linspace(-np.pi / 2, np.pi / 2, seg // 2 + 1); ph = np.linspace(0, 2 * np.pi, seg + 1)
        T, Ph = np.meshgrid(th, ph, indexing='ij')
        f = lambda a: np.sign(a) * np.abs(a) ** e
        U = np.dstack([f(np.cos(T)) * f(np.cos(Ph)), f(np.cos(T)) * f(np.sin(Ph)), f(np.sin(T))])
        h = np.asarray(size, float) / 2
        Nn = nrm(np.sign(U) * np.abs(U) ** ((2 - e) / e) / h)
        Rr, C = T.shape; i, j = np.meshgrid(np.arange(Rr - 1), np.arange(C - 1), indexing='ij'); a = (i * C + j).ravel()
        F = np.r_[np.c_[a, a + 1, a + C + 1], np.c_[a, a + C + 1, a + C]]
        UV = np.c_[(Ph / 6.283 * (h[0] + h[1]) * 6).ravel(), (T / 3.14 * h[2] * 3).ravel()] / tile
        return s.add(mat, xf(dict(p=(U * h).reshape(-1, 3), n=Nn.reshape(-1, 3), uv=UV, f=F), R, c))
