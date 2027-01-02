# High-detail Red Sea Gauntlet hero assets for Unreal Engine 5.8.
# blender --background --python Tools/blender/build_ue_assets.py

import math
import os
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TEX_DIR = os.path.join(ROOT, "SourceArt", "Textures")
MESH_DIR = os.path.join(ROOT, "SourceArt", "Meshes")
os.makedirs(TEX_DIR, exist_ok=True)
os.makedirs(MESH_DIR, exist_ok=True)


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0


def save_png(path, rgba):
    h, w = rgba.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), width=w, height=h, alpha=True)
    img.pixels = rgba.reshape(-1).tolist()
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def fbm(h, w, octaves=5, seed=1):
    rng = np.random.default_rng(seed)
    acc = np.zeros((h, w), dtype=np.float32)
    amp = 1.0
    total = 0.0
    for o in range(octaves):
        gh = max(2, h // (2 ** (octaves - o)))
        gw = max(2, w // (2 ** (octaves - o)))
        grid = rng.random((gh, gw), dtype=np.float32)
        ys = np.linspace(0, gh - 1, h)
        xs = np.linspace(0, gw - 1, w)
        y0 = np.floor(ys).astype(np.int32)
        x0 = np.floor(xs).astype(np.int32)
        y1 = np.clip(y0 + 1, 0, gh - 1)
        x1 = np.clip(x0 + 1, 0, gw - 1)
        fy = (ys - y0)[:, None]
        fx = (xs - x0)[None, :]
        n00 = grid[y0][:, x0]
        n10 = grid[y1][:, x0]
        n01 = grid[y0][:, x1]
        n11 = grid[y1][:, x1]
        n0 = n00 * (1 - fx) + n01 * fx
        n1 = n10 * (1 - fx) + n11 * fx
        acc += (n0 * (1 - fy) + n1 * fy) * amp
        total += amp
        amp *= 0.5
    return acc / total


def height_to_normal(height, strength=4.0):
    dy, dx = np.gradient(height)
    nx = -dx * strength
    ny = -dy * strength
    nz = np.ones_like(height)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    n = np.stack([nx * inv, ny * inv, nz * inv], axis=-1)
    rgba = np.ones((height.shape[0], height.shape[1], 4), dtype=np.float32)
    rgba[..., 0:3] = n * 0.5 + 0.5
    return rgba


def write_pbr(name, albedo, height, metallic, roughness, size=2048):
    if albedo.shape[0] != size:
        # albedo already sized
        pass
    ao = np.clip(0.55 + 0.45 * (1.0 - height), 0.2, 1.0)
    alb = np.ones((size, size, 4), dtype=np.float32)
    alb[..., 0:3] = np.clip(albedo, 0, 1)
    nrm = height_to_normal(height, 6.0)
    orm = np.ones((size, size, 4), dtype=np.float32)
    orm[..., 0] = ao
    orm[..., 1] = np.clip(roughness, 0.04, 1.0)
    orm[..., 2] = np.clip(metallic, 0.0, 1.0)
    save_png(os.path.join(TEX_DIR, f"{name}_albedo.png"), alb)
    save_png(os.path.join(TEX_DIR, f"{name}_normal.png"), nrm)
    save_png(os.path.join(TEX_DIR, f"{name}_orm.png"), orm)
    return {
        "albedo": os.path.join(TEX_DIR, f"{name}_albedo.png"),
        "normal": os.path.join(TEX_DIR, f"{name}_normal.png"),
        "orm": os.path.join(TEX_DIR, f"{name}_orm.png"),
    }


def make_textures():
    s = 2048
    hull_h = fbm(s, s, 6, 11)
    rust = fbm(s, s, 5, 29)
    plates = ((np.arange(s)[:, None] % 128) < 3) | ((np.arange(s)[None, :] % 256) < 3)
    waterline = np.linspace(0, 1, s)[:, None]
    fouling = np.clip((0.42 - waterline) * 3.0, 0, 1) * (0.4 + 0.6 * fbm(s, s, 4, 7))
    hull = np.zeros((s, s, 3), dtype=np.float32)
    hull[..., 0] = 0.18 + 0.10 * hull_h
    hull[..., 1] = 0.30 + 0.12 * hull_h
    hull[..., 2] = 0.46 + 0.14 * hull_h
    rust_m = np.clip(rust - 0.55, 0, 1) * 2.2
    hull[..., 0] = hull[..., 0] * (1 - rust_m) + 0.42 * rust_m
    hull[..., 1] = hull[..., 1] * (1 - rust_m) + 0.18 * rust_m
    hull[..., 2] = hull[..., 2] * (1 - rust_m) + 0.07 * rust_m
    hull[plates] *= 0.72
    hull[..., 0] = hull[..., 0] * (1 - fouling) + 0.12 * fouling
    hull[..., 1] = hull[..., 1] * (1 - fouling) + 0.22 * fouling
    hull[..., 2] = hull[..., 2] * (1 - fouling) + 0.10 * fouling
    write_pbr("hull", hull, hull_h * 0.6 + plates.astype(np.float32) * 0.4, 0.22 + 0.28 * rust_m, 0.34 + 0.28 * rust_m + 0.18 * fouling, s)

    deck_h = fbm(s, s, 5, 3)
    deck = np.zeros((s, s, 3), dtype=np.float32)
    deck[..., 0] = 0.18 + 0.08 * deck_h
    deck[..., 1] = 0.19 + 0.08 * deck_h
    deck[..., 2] = 0.20 + 0.07 * deck_h
    write_pbr("deck", deck, deck_h, 0.35, 0.72, s)

    white_h = fbm(s, s, 4, 5)
    white = np.zeros((s, s, 3), dtype=np.float32)
    white[..., 0] = 0.78 + 0.08 * white_h
    white[..., 1] = 0.80 + 0.07 * white_h
    white[..., 2] = 0.82 + 0.06 * white_h
    write_pbr("white", white, white_h * 0.3, 0.12, 0.38, s)

    metal_h = fbm(s, s, 4, 8)
    metal = np.zeros((s, s, 3), dtype=np.float32)
    metal[..., 0] = 0.22 + 0.1 * metal_h
    metal[..., 1] = 0.23 + 0.1 * metal_h
    metal[..., 2] = 0.24 + 0.1 * metal_h
    write_pbr("gunmetal", metal, metal_h, 0.88, 0.28, s)

    wood_h = fbm(s, s, 5, 13)
    grain = 0.5 + 0.5 * np.sin(np.linspace(0, 80, s)[None, :] + wood_h * 6)
    wood = np.zeros((s, s, 3), dtype=np.float32)
    wood[..., 0] = 0.28 + 0.18 * grain
    wood[..., 1] = 0.18 + 0.10 * grain
    wood[..., 2] = 0.09 + 0.05 * grain
    write_pbr("wood", wood, grain, 0.04, 0.62, s)

    skiff_h = fbm(s, s, 5, 17)
    skiff = np.zeros((s, s, 3), dtype=np.float32)
    skiff[..., 0] = 0.62 + 0.1 * skiff_h
    skiff[..., 1] = 0.70 + 0.08 * skiff_h
    skiff[..., 2] = 0.66 + 0.08 * skiff_h
    write_pbr("skiff", skiff, skiff_h, 0.08, 0.48, s)

    for cname, col in {
        "ctr_blue": (0.12, 0.28, 0.55),
        "ctr_red": (0.55, 0.12, 0.10),
        "ctr_orange": (0.72, 0.32, 0.08),
        "ctr_green": (0.12, 0.38, 0.22),
        "ctr_slate": (0.22, 0.24, 0.26),
    }.items():
        ch = fbm(s, s, 4, hash(cname) % 1000)
        corr = 0.5 + 0.5 * np.sin(np.linspace(0, 90, s)[None, :])
        alb = np.zeros((s, s, 3), dtype=np.float32)
        for i in range(3):
            alb[..., i] = col[i] * (0.75 + 0.25 * ch) * (0.85 + 0.15 * corr)
        write_pbr(cname, alb, corr * 0.5 + ch * 0.5, 0.46, 0.5, s)

    orange_h = fbm(s, s, 3, 21)
    orange = np.zeros((s, s, 3), dtype=np.float32)
    orange[..., 0] = 0.78
    orange[..., 1] = 0.32 + 0.08 * orange_h
    orange[..., 2] = 0.06
    write_pbr("orange", orange, orange_h, 0.2, 0.42, s)


def load_img(path, noncolor=False):
    img = bpy.data.images.load(path, check_existing=True)
    if noncolor:
        img.colorspace_settings.name = "Non-Color"
    return img


def pbr_mat(name, texset, metallic=0.2, roughness=0.5):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    alb = nt.nodes.new("ShaderNodeTexImage")
    alb.image = load_img(texset["albedo"])
    ntex = nt.nodes.new("ShaderNodeTexImage")
    ntex.image = load_img(texset["normal"], True)
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    orm = nt.nodes.new("ShaderNodeTexImage")
    orm.image = load_img(texset["orm"], True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(alb.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(ntex.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    return mat


def tex(name):
    return {
        "albedo": os.path.join(TEX_DIR, f"{name}_albedo.png"),
        "normal": os.path.join(TEX_DIR, f"{name}_normal.png"),
        "orm": os.path.join(TEX_DIR, f"{name}_orm.png"),
    }


def add_cube(name, size, loc, mat, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(scale=True)
    if mat:
        obj.data.materials.append(mat)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.cube_project(cube_size=2.0)
    bpy.ops.object.mode_set(mode="OBJECT")
    return obj


def add_cyl(name, radius, depth, loc, mat, rot=(0, 0, 0), verts=24):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=depth, location=loc, rotation=rot)
    obj = bpy.context.active_object
    obj.name = name
    if mat:
        obj.data.materials.append(mat)
    return obj


def add_uvsphere(name, radius, loc, mat, scale=(1, 1, 1)):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=radius, location=loc, segments=24, ring_count=12)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = scale
    bpy.ops.object.transform_apply(scale=True)
    if mat:
        obj.data.materials.append(mat)
    return obj


def loft_hull(name, stations, mat):
    bm = bmesh.new()
    rings = []
    for st in stations:
        y, half, z0, z1, flare = st
        ring = []
        pts = [
            (-half, y, z0),
            (-flare, y, (z0 + z1) * 0.45),
            (-flare, y, z1),
            (flare, y, z1),
            (flare, y, (z0 + z1) * 0.45),
            (half, y, z0),
        ]
        for p in pts:
            ring.append(bm.verts.new(p))
        rings.append(ring)
    bm.verts.ensure_lookup_table()
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        for k in range(len(a)):
            k2 = (k + 1) % len(a)
            bm.faces.new((a[k], a[k2], b[k2], b[k]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    if mat:
        obj.data.materials.append(mat)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.shade_smooth()
    obj.select_set(False)
    return obj


def join_all(name):
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    bpy.ops.object.join()
    obj = bpy.context.active_object
    obj.name = name
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return obj


def export_mesh(basename):
    fbx = os.path.join(MESH_DIR, basename + ".fbx")
    glb = os.path.join(MESH_DIR, basename + ".glb")
    bpy.ops.export_scene.fbx(
        filepath=fbx,
        use_selection=False,
        apply_scale_options="FBX_SCALE_ALL",
        axis_forward="-Z",
        axis_up="Y",
        bake_space_transform=True,
        path_mode="AUTO",
        embed_textures=False,
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
    )
    bpy.ops.export_scene.gltf(
        filepath=glb,
        export_format="GLB",
        export_apply=True,
        export_image_format="NONE",
    )
    print("Exported", fbx, glb)


def build_cargo():
    reset()
    hull = pbr_mat("hull", tex("hull"), 0.5, 0.42)
    deck = pbr_mat("deck", tex("deck"), 0.3, 0.74)
    white = pbr_mat("white", tex("white"), 0.12, 0.38)
    metal = pbr_mat("gunmetal", tex("gunmetal"), 0.88, 0.28)
    orange = pbr_mat("orange", tex("orange"), 0.2, 0.42)
    wood = pbr_mat("wood", tex("wood"), 0.04, 0.62)
    ctrs = [pbr_mat(n, tex(n), 0.46, 0.5) for n in ("ctr_blue", "ctr_red", "ctr_orange", "ctr_green", "ctr_slate")]

    stations = []
    for i, y in enumerate(np.linspace(-28, 30, 24)):
        t = (y + 28) / 58
        bow = max(0.0, (y - 16) / 14)
        half = 7.4 * (1.0 - bow * 0.92)
        flare = half + 0.35
        z0 = -3.1 + bow * 1.4
        z1 = 5.4 + bow * 1.6
        stations.append((float(y), float(half), float(z0), float(z1), float(flare)))
    loft_hull("Hull", stations, hull)

    add_cube("BootTop", (15.2, 56.0, 0.28), (0, 0, 0.15), white)
    add_cube("MainDeck", (13.6, 48.0, 0.18), (0, -1.0, 5.45), deck)
    add_cube("Forecastle", (10.0, 8.0, 0.22), (0, 24.0, 6.4), deck)
    add_cube("Breakwater", (8.4, 0.4, 1.4), (0, 20.5, 6.9), white, rot=(math.radians(-12), 0, 0))

    # Superstructure and detailed bridge
    add_cube("House1", (11.4, 9.2, 3.2), (0, -16.5, 7.2), white)
    add_cube("House2", (10.2, 7.4, 3.0), (0, -16.6, 10.3), white)
    add_cube("Bridge", (10.6, 5.2, 2.4), (0, -16.2, 13.0), white)
    glass = bpy.data.materials.new("glass")
    glass.use_nodes = True
    gbsdf = glass.node_tree.nodes.get("Principled BSDF")
    gbsdf.inputs["Base Color"].default_value = (0.04, 0.08, 0.12, 1)
    gbsdf.inputs["Metallic"].default_value = 0.9
    gbsdf.inputs["Roughness"].default_value = 0.05
    if "Transmission Weight" in gbsdf.inputs:
        gbsdf.inputs["Transmission Weight"].default_value = 0.7
    add_cube("BridgeGlass", (10.3, 5.0, 1.15), (0, -16.2, 13.15), glass)
    add_cube("BridgeRoof", (11.2, 5.6, 0.28), (0, -16.2, 14.35), white)
    add_cube("WingP", (2.2, 4.4, 0.16), (-6.6, -16.2, 12.15), deck)
    add_cube("WingS", (2.2, 4.4, 0.16), (6.6, -16.2, 12.15), deck)
    for x in (-4.4, -2.2, 0, 2.2, 4.4):
        add_cube("Mullion", (0.12, 5.05, 1.2), (x, -16.2, 13.15), metal)

    add_cyl("Funnel", 1.7, 5.2, (0, -21.4, 13.4), metal, verts=28)
    add_cyl("FunnelStripe", 1.78, 0.7, (0, -21.4, 13.6), orange, verts=28)
    add_cyl("Mast", 0.14, 7.2, (0, -16.2, 18.0), white, verts=12)
    add_cube("Yard", (5.2, 0.12, 0.12), (0, -16.2, 19.6), white)
    add_uvsphere("Radar", 0.35, (0, -16.2, 21.8), white, scale=(5.2, 0.4, 0.4))
    add_uvsphere("SatcomP", 0.7, (-3.4, -17.4, 15.0), white)
    add_uvsphere("SatcomS", 0.7, (3.4, -17.4, 15.0), white)

    # Crane
    add_cyl("CranePed", 0.85, 6.0, (0, 1.2, 8.5), orange, verts=16)
    add_cube("CraneCab", (1.7, 2.2, 1.8), (0, 1.4, 12.0), orange)
    add_cube("CraneBoom", (0.28, 14.0, 0.28), (0, 8.0, 13.4), orange, rot=(math.radians(-16), 0, 0))
    add_cyl("CraneCable", 0.04, 6.5, (0, 14.2, 11.4), metal, verts=8)

    # Containers
    colors_i = 0
    for row, y in enumerate((-6.0, 2.5, 11.0)):
        for col, x in enumerate((-3.6, 0.0, 3.6)):
            stack = 2 if (row + col) % 2 == 0 else 1
            if row == 2:
                stack = 1
            for s in range(stack):
                add_cube(
                    f"Ctr_{row}_{col}_{s}",
                    (3.2, 6.4, 2.6),
                    (x, y, 6.9 + s * 2.65),
                    ctrs[colors_i % len(ctrs)],
                )
                colors_i += 1

    # Railings
    for side in (-1, 1):
        for y in np.linspace(-24, 24, 18):
            add_cyl("Stanchion", 0.04, 1.15, (side * 6.9, float(y), 6.15), metal, verts=8)
        add_cube("Rail", (0.05, 48.0, 0.05), (side * 6.9, 0.0, 6.7), metal)
        add_cube("RailMid", (0.04, 48.0, 0.04), (side * 6.9, 0.0, 6.25), metal)

    # Barbed / razor wire coils along gunwales
    for side in (-1, 1):
        for i, y in enumerate(np.linspace(-22, 22, 28)):
            bpy.ops.mesh.primitive_torus_add(
                major_radius=0.28,
                minor_radius=0.035,
                location=(side * 7.15, float(y), 6.95),
                rotation=(0, math.radians(90), 0),
            )
            coil = bpy.context.active_object
            coil.name = f"Wire_{side}_{i}"
            coil.data.materials.append(metal)

    # Lifeboats
    for side in (-1, 1):
        add_uvsphere("Lifeboat", 0.9, (side * 6.5, -16.4, 9.6), orange, scale=(0.8, 2.3, 0.7))
        add_cube("DavitA", (0.14, 0.14, 1.6), (side * 6.1, -14.8, 9.6), white)
        add_cube("DavitB", (0.14, 0.14, 1.6), (side * 6.1, -18.0, 9.6), white)

    # Anchor gear
    add_cyl("Windlass", 0.45, 2.4, (0, 26.2, 6.9), metal, rot=(0, math.radians(90), 0), verts=16)
    for side in (-1, 1):
        add_cube("Anchor", (0.3, 0.18, 1.5), (side * 4.6, 25.4, 4.4), metal)

    join_all("SM_CargoShip")
    export_mesh("SM_CargoShip")


def build_skiff():
    reset()
    hull = pbr_mat("skiff", tex("skiff"), 0.08, 0.48)
    wood = pbr_mat("wood", tex("wood"), 0.04, 0.62)
    metal = pbr_mat("gunmetal", tex("gunmetal"), 0.88, 0.28)
    orange = pbr_mat("orange", tex("orange"), 0.2, 0.42)

    stations = []
    for y in np.linspace(-4.6, 4.8, 16):
        t = (y + 4.6) / 9.4
        bow = max(0.0, (y - 2.2) / 2.6)
        half = 1.15 * (1.0 - bow * 0.85)
        stations.append((float(y), float(half), -0.55 + bow * 0.2, 0.55 + bow * 0.25, float(half + 0.08)))
    loft_hull("SkiffHull", stations, hull)
    add_cube("Deck", (1.9, 7.4, 0.08), (0, -0.2, 0.42), wood)
    add_cube("GunwaleP", (0.08, 8.4, 0.18), (-1.12, 0.0, 0.58), hull)
    add_cube("GunwaleS", (0.08, 8.4, 0.18), (1.12, 0.0, 0.58), hull)
    add_cube("BenchA", (1.6, 0.28, 0.08), (0, -1.6, 0.62), wood)
    add_cube("BenchB", (1.6, 0.28, 0.08), (0, 0.6, 0.62), wood)
    add_cyl("HMG", 0.07, 1.3, (0, 3.3, 0.95), metal, rot=(math.radians(90), 0, 0), verts=12)
    add_cube("HMGMount", (0.28, 0.28, 0.45), (0, 3.1, 0.7), metal)
    for x in (-0.38, 0.38):
        add_cyl("Outboard", 0.18, 0.85, (x, -4.55, 0.15), metal, verts=16)
        add_cyl("Prop", 0.16, 0.08, (x, -5.05, -0.25), metal, rot=(math.radians(90), 0, 0), verts=12)
        add_cube("Cowl", (0.32, 0.55, 0.42), (x, -4.45, 0.55), orange)
    add_cube("Fuel", (0.38, 0.38, 0.5), (-0.55, -2.4, 0.7), orange)
    add_cube("Fuel2", (0.38, 0.38, 0.5), (0.55, -2.4, 0.7), orange)
    join_all("SM_PirateSkiff")
    export_mesh("SM_PirateSkiff")


def build_turret():
    reset()
    metal = pbr_mat("gunmetal", tex("gunmetal"), 0.9, 0.26)
    add_cyl("Pedestal", 0.38, 0.7, (0, 0, 0.35), metal, verts=20)
    add_cube("Cradle", (0.7, 0.9, 0.35), (0, 0, 0.85), metal)
    add_cyl("Barrel", 0.07, 2.1, (0, 1.15, 0.95), metal, rot=(math.radians(90), 0, 0), verts=16)
    add_cyl("Jacket", 0.11, 0.7, (0, 0.45, 0.95), metal, rot=(math.radians(90), 0, 0), verts=16)
    add_cube("AmmoCan", (0.28, 0.42, 0.32), (0.42, -0.1, 0.85), metal)
    add_cube("Shield", (1.15, 0.08, 0.7), (0, 0.35, 1.15), metal)
    join_all("SM_Turret50")
    export_mesh("SM_Turret50")


def build_cannon():
    reset()
    metal = pbr_mat("gunmetal", tex("gunmetal"), 0.86, 0.3)
    orange = pbr_mat("orange", tex("orange"), 0.2, 0.42)
    add_cyl("Base", 0.42, 0.28, (0, 0, 0.14), metal, verts=20)
    add_cyl("Riser", 0.16, 0.9, (0, 0, 0.7), metal, verts=16)
    add_cyl("Nozzle", 0.12, 1.4, (0, 0.7, 1.15), orange, rot=(math.radians(78), 0, 0), verts=16)
    add_cube("Wheel", (0.08, 0.55, 0.55), (0.28, 0, 1.05), metal)
    join_all("SM_WaterCannon")
    export_mesh("SM_WaterCannon")


if __name__ == "__main__":
    print("Generating 2K PBR textures...")
    make_textures()
    print("Building cargo ship...")
    build_cargo()
    print("Building pirate skiff...")
    build_skiff()
    print("Building turret...")
    build_turret()
    print("Building water cannon...")
    build_cannon()
    print("Done.")
