# Unreal Editor Python: import prepared assets and build materials for the graphics overhaul.
import os, sys, json, struct, array, traceback
import unreal

ROOT = os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.path.insert(0, os.path.join(ROOT, 'Tools', 'gfx'))
import waves, fxshader
SRC = os.path.join(ROOT, 'Saved', 'GfxBuild')
DST = '/Game/Gfx'
AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
ST = unreal.MaterialSamplerType
errors = []
logf = open(os.path.join(SRC, 'import_log.txt'), 'w')

def log(*a):
    s = ' '.join(str(x) for x in a); logf.write(s + '\n'); logf.flush(); unreal.log('[RSG-GFX] ' + s)

def err(*a):
    errors.append(' '.join(str(x) for x in a)); log('ERROR', *a)

def setp(o, k, v, must=False):
    try:
        o.set_editor_property(k, v); return True
    except Exception as e:
        (err if must else log)('setp failed', k, e); return False

def do_import(fn, dest, name=None):
    t = unreal.AssetImportTask()
    t.filename = fn; t.destination_path = dest; t.automated = True; t.save = True; t.replace_existing = True
    if name: t.destination_name = name
    AT.import_asset_tasks([t])
    return list(t.get_editor_property('imported_object_paths') or [])

# ---------- textures ----------
TEX = {}
def tex(name, kind):
    if name in TEX: return TEX[name]
    do_import(os.path.join(SRC, name + '.png'), DST + '/Tex', name)
    t = EAL.load_asset(DST + '/Tex/' + name)
    if not t: raise RuntimeError('texture import failed ' + name)
    if kind == 'n':
        setp(t, 'compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP); setp(t, 'srgb', False)
    elif kind == 'l':
        setp(t, 'compression_settings', unreal.TextureCompressionSettings.TC_DEFAULT); setp(t, 'srgb', False)
    elif kind == 'fx':
        setp(t, 'compression_settings', unreal.TextureCompressionSettings.TC_DEFAULT); setp(t, 'srgb', False)
        setp(t, 'address_x', unreal.TextureAddress.TA_CLAMP); setp(t, 'address_y', unreal.TextureAddress.TA_CLAMP)
    else:
        setp(t, 'srgb', True)
    EAL.save_loaded_asset(t)
    TEX[name] = t
    return t

# ---------- material helpers ----------
class G:
    def __init__(s, name):
        path = DST + '/Mat/' + name
        if EAL.does_asset_exist(path):
            s.m = EAL.load_asset(path); MEL.delete_all_material_expressions(s.m)
        else:
            s.m = AT.create_asset(name, DST + '/Mat', unreal.Material, unreal.MaterialFactoryNew())
        s.name = name; s.i = 0
    def n(s, cls, **kw):
        s.i += 1
        e = MEL.create_material_expression(s.m, getattr(unreal, 'MaterialExpression' + cls), -1400 + (s.i // 12) * 300, (s.i % 12) * 160)
        for k, v in kw.items(): setp(e, k, v, True)
        return e
    def link(s, a, ao, b, bi):
        if not MEL.connect_material_expressions(a, ao, b, bi): err(s.name, 'link failed', ao, '->', bi)
    def out(s, a, ao, prop):
        if not MEL.connect_material_property(a, ao, prop): err(s.name, 'out failed', ao, prop)
    def sample(s, t, kind):
        return s.n('TextureSample', texture=t, sampler_type={'c': ST.SAMPLERTYPE_COLOR, 'n': ST.SAMPLERTYPE_NORMAL}.get(kind, ST.SAMPLERTYPE_LINEAR_COLOR))
    def c1(s, v): return s.n('Constant', r=float(v))
    def c3(s, v): return s.n('Constant3Vector', constant=unreal.LinearColor(v[0], v[1], v[2], 1))
    def custom(s, code, otype, inputs, extra=()):
        e = s.n('Custom')
        setp(e, 'code', code, True); setp(e, 'output_type', OT[otype], True); setp(e, 'description', s.name)
        L = []
        for k in inputs:
            ci = unreal.CustomInput(); ci.set_editor_property('input_name', k); L.append(ci)
        setp(e, 'inputs', L, True)
        if extra:
            X = []
            for k, t in extra:
                co = unreal.CustomOutput(); co.set_editor_property('output_name', k); co.set_editor_property('output_type', OT[t]); X.append(co)
            setp(e, 'additional_outputs', X, True)
        for k, (src, so) in inputs.items(): s.link(src, so, e, k)
        return e
    def done(s):
        MEL.recompile_material(s.m); EAL.save_loaded_asset(s.m); log('material', s.name); return s.m

OT = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 2: unreal.CustomMaterialOutputType.CMOT_FLOAT2,
      3: unreal.CustomMaterialOutputType.CMOT_FLOAT3, 4: unreal.CustomMaterialOutputType.CMOT_FLOAT4}

def model_mat(mn, d):
    g = G('M_' + mn)
    setp(g.m, 'two_sided', True)
    if d['kind'] == 'glow':
        setp(g.m, 'shading_model', unreal.MaterialShadingModel.MSM_UNLIT, True)
        g.out(g.c3(d['color']), '', MP.MP_EMISSIVE_COLOR)
    elif d['kind'] == 'pbr':
        a = g.sample(tex('T_%s_A' % mn, 'c'), 'c'); o = g.sample(tex('T_%s_O' % mn, 'l'), 'l'); n = g.sample(tex('T_%s_N' % mn, 'n'), 'n')
        g.out(a, 'RGB', MP.MP_BASE_COLOR); g.out(n, 'RGB', MP.MP_NORMAL)
        g.out(o, 'R', MP.MP_AMBIENT_OCCLUSION); g.out(o, 'G', MP.MP_ROUGHNESS); g.out(o, 'B', MP.MP_METALLIC)
    elif d['kind'] == 'flat':
        g.out(g.sample(tex('T_%s_A' % mn, 'c'), 'c'), 'RGB', MP.MP_BASE_COLOR)
        g.out(g.c1(d['rough']), '', MP.MP_ROUGHNESS); g.out(g.c1(0.2), '', MP.MP_SPECULAR)
    else:
        g.out(g.c3(d['color']), '', MP.MP_BASE_COLOR); g.out(g.c1(d['rough']), '', MP.MP_ROUGHNESS); g.out(g.c1(d['metal']), '', MP.MP_METALLIC)
    return g.done()

def ocean_mat():
    g = G('M_Ocean2')
    setp(g.m, 'blend_mode', unreal.BlendMode.BLEND_MASKED, True)
    setp(g.m, 'tangent_space_normal', False, True)
    setp(g.m, 'two_sided', True)
    wp = g.n('WorldPosition'); cam = g.n('CameraPositionWS')
    T = g.n('ScalarParameter', parameter_name='T', default_value=0.0)
    w = g.custom(waves.wpo(), 3, {'WP': (wp, ''), 'Cam': (cam, ''), 'T': (T, '')})
    g.out(w, '', MP.MP_WORLD_POSITION_OFFSET)
    ins = {'WP': (wp, ''), 'Cam': (cam, ''), 'T': (T, '')}
    for k, tn in (('Slope', 'T_WaterSlope'), ('Foam', 'T_WaterFoam')):
        ins[k] = (g.n('TextureObject', texture=tex(tn, 'l'), sampler_type=ST.SAMPLERTYPE_LINEAR_COLOR), '')
    for k in waves.INPUTS[5:]:
        v = g.n('VectorParameter', parameter_name=k, default_value=unreal.LinearColor(0, 0, 0, 0))
        ap = g.n('AppendVector'); g.link(v, '', ap, 'A'); g.link(v, 'A', ap, 'B')
        ins[k] = (ap, '')
    body = waves.body()
    outs = [('OutN', 3, 'N', MP.MP_NORMAL), ('OutE', 3, 'emis', MP.MP_EMISSIVE_COLOR), ('OutR', 1, 'rough', MP.MP_ROUGHNESS), ('OutM', 1, 'cut', MP.MP_OPACITY_MASK)]
    ok = False
    try:
        code = body + ''.join('%s = %s;\n' % (o, v) for o, _, v, _ in outs) + 'return baseC;'
        c = g.custom(code, 3, ins, [(o, t) for o, t, _, _ in outs])
        ok = all(MEL.connect_material_property(c, o, p) for o, _, _, p in outs)
        if ok: g.out(c, '', MP.MP_BASE_COLOR)
        else: MEL.delete_material_expression(g.m, c)
    except Exception as e:
        log('additional outputs unavailable', e)
    if not ok:
        log('using split custom nodes')
        g.out(g.custom(body + 'return baseC;', 3, ins), '', MP.MP_BASE_COLOR)
        for o, t, v, p in outs:
            g.out(g.custom(body + 'return %s;' % v, t, ins), '', p)
    g.out(g.c1(0.25), '', MP.MP_SPECULAR)
    return g.done()

def fx_inputs(g, t):
    vc = g.n('VertexColor'); s = g.sample(t, 'fx')
    ins = {'C': (vc, ''), 'Al': (vc, 'A'), 'S': (s, 'RGB')}
    for i in (1, 2, 3): ins['U%d' % i] = (g.n('TextureCoordinate', coordinate_index=i), '')
    ins['SD'] = (g.n('SceneDepth'), ''); ins['PD'] = (g.n('PixelDepth'), '')
    return ins

def fx_mats():
    t = tex('T_FxSheet', 'fx')
    g = G('M_FxSoft2')
    setp(g.m, 'blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT, True)
    setp(g.m, 'shading_model', unreal.MaterialShadingModel.MSM_UNLIT, True); setp(g.m, 'two_sided', True)
    ins = fx_inputs(g, t)
    g.out(g.custom(fxshader.SOFT + 'return col;', 3, ins), '', MP.MP_EMISSIVE_COLOR)
    g.out(g.custom(fxshader.SOFT + 'return a;', 1, ins), '', MP.MP_OPACITY)
    g.done()
    g = G('M_FxGlow2')
    setp(g.m, 'blend_mode', unreal.BlendMode.BLEND_ADDITIVE, True)
    setp(g.m, 'shading_model', unreal.MaterialShadingModel.MSM_UNLIT, True); setp(g.m, 'two_sided', True)
    g.out(g.custom(fxshader.GLOW, 3, fx_inputs(g, t)), '', MP.MP_EMISSIVE_COLOR)
    g.done()

# ---------- meshes ----------
def find_mesh(folder, paths):
    for p in list(paths) + list(EAL.list_assets(folder, recursive=True, include_folder=False)):
        a = EAL.load_asset(p)
        if isinstance(a, unreal.StaticMesh): return a
    return None

def import_mesh(name, fn=None):
    folder = DST + '/Mesh/' + name
    if EAL.does_directory_exist(folder): EAL.delete_directory(folder)
    paths = do_import(fn or os.path.join(SRC, name + '.glb'), folder)
    m = find_mesh(folder, paths)
    if not m: raise RuntimeError('mesh import failed: %s %s' % (name, paths))
    return m

def bounds(m):
    b = m.get_bounding_box(); return [b.min.x, b.min.y, b.min.z], [b.max.x, b.max.y, b.max.z]

def calibrate():
    """Probe spans (0..400, 0..200, 0..100). Returns per-imported-axis (src axis, sign) and scale."""
    lo, hi = bounds(import_mesh('SM_Probe'))
    log('probe bounds', lo, hi)
    ext = [hi[i] - lo[i] for i in range(3)]
    order = sorted(range(3), key=lambda i: -ext[i])  # order[src] = imported axis
    scale = 400.0 / ext[order[0]]
    mp = [None] * 3
    for src, ax in enumerate(order):
        mp[ax] = (src, 1 if hi[ax] > -lo[ax] else -1)
    return mp, scale

def rewrite(name, mp, scale):
    b = open(os.path.join(SRC, name + '.glb'), 'rb').read()
    n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); blob = bytearray(b[28 + n:])
    inv = [None] * 3
    for ax, (src, sg) in enumerate(mp): inv[src] = (ax, sg)
    perm = [mp[i][0] for i in range(3)]
    det = (1 if perm in ([0, 1, 2], [1, 2, 0], [2, 0, 1]) else -1)
    for _, sg in mp: det *= sg
    def rw(ai, fn_, code='f'):
        a = j['accessors'][ai]; v = j['bufferViews'][a['bufferView']]
        arr = array.array(code); arr.frombytes(bytes(blob[v['byteOffset']:v['byteOffset'] + v['byteLength']]))
        r = fn_(arr); blob[v['byteOffset']:v['byteOffset'] + v['byteLength']] = arr.tobytes(); return a, r
    def xf(k):
        def fn_(arr):
            lo = [1e30] * 3; hi = [-1e30] * 3
            for i in range(0, len(arr), 3):
                want = (arr[i], arr[i + 2], arr[i + 1])
                mine = [want[inv[s][0]] * inv[s][1] * k for s in range(3)]
                gl = (mine[0], mine[2], mine[1])
                for c in range(3):
                    arr[i + c] = gl[c]; lo[c] = min(lo[c], gl[c]); hi[c] = max(hi[c], gl[c])
            return lo, hi
        return fn_
    def flip(arr):
        for i in range(0, len(arr), 3): arr[i + 1], arr[i + 2] = arr[i + 2], arr[i + 1]
    for pr in j['meshes'][0]['primitives']:
        a, (lo, hi) = rw(pr['attributes']['POSITION'], xf(scale)); a['min'] = lo; a['max'] = hi
        rw(pr['attributes']['NORMAL'], xf(1.0))
        if det < 0: rw(pr['indices'], flip, 'I')
    js = json.dumps(j).encode(); js += b' ' * (-len(js) % 4)
    out = os.path.join(SRC, 'fixed', name + '.glb'); os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'wb') as f:
        f.write(struct.pack('<III', 0x46546C67, 2, 28 + len(js) + len(blob)) + struct.pack('<II', len(js), 0x4E4F534A) + js + struct.pack('<II', len(blob), 0x004E4942) + bytes(blob))
    return out

def setup_mesh(name, info, mats, mp, scale):
    ident = mp == [(0, 1), (1, 1), (2, 1)] and abs(scale - 1) < 1e-3
    m = import_mesh(name, None if ident else rewrite(name, mp, scale))
    try:
        ns = m.get_editor_property('nanite_settings'); ns.set_editor_property('enabled', False); m.set_editor_property('nanite_settings', ns)
    except Exception as e: log('nanite', e)
    slots = m.get_editor_property('static_materials')
    for i, s in enumerate(slots):
        sn = str(s.get_editor_property('material_slot_name'))
        key = sn if sn in mats else next((k for k in sorted(info['slots'], key=len, reverse=True) if k in sn), None)
        if key is None and len(slots) == len(info['slots']):
            key = info['slots'][i]; log('slot fallback by index', sn, key)
        if key is None: err('unmatched slot', name, sn); continue
        m.set_material(i, mats[key])
    EAL.save_loaded_asset(m)
    final = DST + '/Mesh/' + name + '_F'
    if EAL.does_asset_exist(final): EAL.delete_asset(final)
    if not EAL.duplicate_asset(m.get_path_name().split('.')[0], final): raise RuntimeError('duplicate failed ' + name)
    EAL.save_asset(final)
    lo, hi = bounds(m); log('mesh', name, lo, hi, 'expected', info['min'], info['max'])
    if max(abs(lo[i] - info['min'][i]) + abs(hi[i] - info['max'][i]) for i in range(3)) > 0.05 * (info['max'][0] - info['min'][0]) + 5:
        err('bounds mismatch', name)

def main():
    man = json.load(open(os.path.join(SRC, 'manifest.json')))
    for fn_ in (() if man.get('only') else (ocean_mat, fx_mats)):
        try: fn_()
        except Exception: err(traceback.format_exc())
    mats = {}
    for mn, d in man['materials'].items():
        try:
            if d['kind'] == 'reuse':
                mats[mn] = EAL.load_asset(DST + '/Mat/M_' + mn)
                if not mats[mn]: err('missing material', mn)
            else: mats[mn] = model_mat(mn, d)
        except Exception: err(mn, traceback.format_exc())
    mp, scale = calibrate(); log('axis map', mp, scale)
    for name, info in man['meshes'].items():
        try: setup_mesh(name, info, mats, mp, scale)
        except Exception: err(name, traceback.format_exc())
    for sn in man.get('sounds', []):
        # audio is optional: failures are logged but do not fail the import
        try:
            do_import(os.path.join(SRC, 'S_%s.wav' % sn), DST + '/Snd', 'S_' + sn)
            w = EAL.load_asset(DST + '/Snd/S_' + sn)
            if not w: log('sound import failed', sn); continue
            if sn == 'sea': setp(w, 'looping', True); EAL.save_loaded_asset(w)
            log('sound', sn)
        except Exception as e: log('sound import failed', sn, e)

try:
    main()
except Exception:
    err(traceback.format_exc())
log('RESULT', 'FAILED %d' % len(errors) if errors else 'OK')
logf.close()
