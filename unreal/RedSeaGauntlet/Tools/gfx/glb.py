import json, struct, numpy as np, io

CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}

def read_glb(path):
    b = open(path, 'rb').read()
    n = struct.unpack('<I', b[12:16])[0]
    j = json.loads(b[20:20 + n])
    o = 20 + n
    m = struct.unpack('<I', b[o:o + 4])[0]
    return j, b[o + 8:o + 8 + m]

def view(j, buf, i):
    v = j['bufferViews'][i]
    o = v.get('byteOffset', 0)
    return buf[o:o + v['byteLength']]

def acc(j, buf, i):
    a = j['accessors'][i]
    v = j['bufferViews'][a['bufferView']]
    dt = np.dtype(CT[a['componentType']]); nc = NC[a['type']]
    o = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    st = v.get('byteStride', dt.itemsize * nc)
    r = np.ndarray((a['count'], nc), dt, buf, o, (st, dt.itemsize)).copy()
    if a.get('normalized'):
        r = r.astype(np.float32) / np.iinfo(dt).max
    return r

def node_m(n):
    if 'matrix' in n:
        return np.array(n['matrix'], float).reshape(4, 4).T
    x, y, z, w = n.get('rotation', [0, 0, 0, 1])
    R = np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
                  [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
                  [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])
    M = np.eye(4)
    M[:3, :3] = R * np.array(n.get('scale', [1, 1, 1]))
    M[:3, 3] = n.get('translation', [0, 0, 0])
    return M

def load(path):
    """Return dict material index -> dict(p,n,uv,f) in glTF space, plus json and buffer."""
    j, buf = read_glb(path)
    parts = {}
    def walk(i, P):
        n = j['nodes'][i]
        M = P @ node_m(n)
        if 'mesh' in n:
            for pr in j['meshes'][n['mesh']]['primitives']:
                if pr.get('mode', 4) != 4:
                    continue
                at = pr['attributes']
                p = acc(j, buf, at['POSITION']).astype(float)
                f = acc(j, buf, pr['indices']).reshape(-1, 3).astype(np.int64) if 'indices' in pr else np.arange(len(p)).reshape(-1, 3)
                uv = acc(j, buf, at['TEXCOORD_0']).astype(float) if 'TEXCOORD_0' in at else np.zeros((len(p), 2))
                p = p @ M[:3, :3].T + M[:3, 3]
                if 'NORMAL' in at:
                    nn = acc(j, buf, at['NORMAL']).astype(float) @ np.linalg.inv(M[:3, :3])
                else:
                    nn = vnormals(p, f)
                nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-12)
                if np.linalg.det(M[:3, :3]) < 0:
                    f = f[:, ::-1]
                parts.setdefault(pr.get('material', -1), []).append(dict(p=p, n=nn, uv=uv, f=f))
        for c in n.get('children', []):
            walk(c, M)
    for r in j['scenes'][j.get('scene', 0)]['nodes']:
        walk(r, np.eye(4))
    return {k: merge(v) for k, v in parts.items()}, j, buf

def vnormals(p, f):
    fn = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
    n = np.zeros_like(p)
    for k in range(3):
        np.add.at(n, f[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)

def merge(L):
    off = 0; F = []
    for m in L:
        F.append(m['f'] + off); off += len(m['p'])
    return dict(p=np.concatenate([m['p'] for m in L]), n=np.concatenate([m['n'] for m in L]),
                uv=np.concatenate([m['uv'] for m in L]), f=np.concatenate(F))

def image(j, buf, texinfo):
    if not texinfo:
        return None
    from PIL import Image
    t = j['textures'][texinfo['index']]
    im = j['images'][t['source']]
    return Image.open(io.BytesIO(view(j, buf, im['bufferView'])))

def write_glb(path, parts):
    """parts: list of (material_name, mesh in UE-like space: X fwd, Y right, Z up, meters, left-handed)."""
    blob = bytearray(); views = []; accs = []; prims = []; mats = []
    def add(a, ct, ty, target, mm=False):
        while len(blob) % 4: blob.append(0)
        d = a.tobytes(); views.append(dict(buffer=0, byteOffset=len(blob), byteLength=len(d), target=target)); blob.extend(d)
        e = dict(bufferView=len(views) - 1, componentType=ct, count=len(a), type=ty)
        if mm:
            e['min'] = a.min(0).tolist(); e['max'] = a.max(0).tolist()
        accs.append(e); return len(accs) - 1
    for i, (name, m) in enumerate(parts):
        # UE (x,y,z) -> glTF (x, z, y)
        p = m['p'][:, [0, 2, 1]].astype(np.float32)
        n = m['n'][:, [0, 2, 1]].astype(np.float32)
        uv = m['uv'].astype(np.float32)
        f = m['f'].astype(np.uint32).reshape(-1)
        prims.append(dict(attributes=dict(POSITION=add(p, 5126, 'VEC3', 34962, True), NORMAL=add(n, 5126, 'VEC3', 34962),
                                          TEXCOORD_0=add(uv, 5126, 'VEC2', 34962)), indices=add(f, 5125, 'SCALAR', 34963), material=i))
        mats.append(dict(name=name))
    while len(blob) % 4: blob.append(0)
    nm = path.replace('\\', '/').split('/')[-1][:-4]
    j = dict(asset=dict(version='2.0'), scene=0, scenes=[dict(nodes=[0])], nodes=[dict(mesh=0, name=nm)],
             meshes=[dict(name=nm, primitives=prims)], materials=mats, accessors=accs, bufferViews=views, buffers=[dict(byteLength=len(blob))])
    js = json.dumps(j).encode(); js += b' ' * (-len(js) % 4)
    with open(path, 'wb') as fh:
        fh.write(struct.pack('<III', 0x46546C67, 2, 28 + len(js) + len(blob)))
        fh.write(struct.pack('<II', len(js), 0x4E4F534A) + js)
        fh.write(struct.pack('<II', len(blob), 0x004E4942) + bytes(blob))
