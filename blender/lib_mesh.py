# Shared Blender 5.2 helpers for RED SEA GAUNTLET PBR GLB export.
# Coordinates: Blender X = starboard, Y = stern (+Y) / bow (-Y), Z = up.
# glTF Y-up export maps that to Three.js: X starboard, Y up, Z bow.

import math
import os
from mathutils import Vector

import bpy
import bmesh

from lib_textures import generate_all


ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
MODELS_DIR = os.path.join(ROOT, "public", "models")
PREVIEW_DIR = os.path.join(ROOT, "blender", "previews")
TEXTURES = {}


def ensure_textures():
    global TEXTURES
    if not TEXTURES:
        TEXTURES = generate_all()
    return TEXTURES


def reset_scene():
    ensure_textures()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0
    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs[0].default_value = (0.42, 0.62, 0.82, 1.0)
        bg.inputs[1].default_value = 0.85


def _principled(mat):
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    if bsdf is None:
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        out = nt.nodes.get("Material Output") or nt.nodes.new("ShaderNodeOutputMaterial")
        nt.links.new(bsdf.outputs[0], out.inputs[0])
    return bsdf


def make_material(name, color, metallic=0.0, roughness=0.5, emission=None, emission_strength=0.0, alpha=1.0):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    bsdf = _principled(mat)
    rgba = (color[0], color[1], color[2], alpha)
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = 0.5
    if emission is not None:
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (emission[0], emission[1], emission[2], 1.0)
        elif "Emission" in bsdf.inputs:
            bsdf.inputs["Emission"].default_value = (emission[0], emission[1], emission[2], 1.0)
        if "Emission Strength" in bsdf.inputs:
            bsdf.inputs["Emission Strength"].default_value = emission_strength
    if alpha < 0.999:
        mat.blend_method = "BLEND"
        if "Alpha" in bsdf.inputs:
            bsdf.inputs["Alpha"].default_value = alpha
        if "Transmission Weight" in bsdf.inputs:
            bsdf.inputs["Transmission Weight"].default_value = 0.72
    return mat


def _load_image(path, non_color=False):
    img = bpy.data.images.load(path, check_existing=True)
    img.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
    return img


def _gltf_occlusion_group():
    name = "glTF Material Output"
    group = bpy.data.node_groups.get(name)
    if group:
        return group
    group = bpy.data.node_groups.new(name, "ShaderNodeTree")
    group.interface.new_socket(name="Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    return group


def make_pbr_material(name, texture_key, metallic=0.4, roughness=0.5, emission=None, emission_strength=0.0):
    """Principled PBR material with embedded albedo, normal and ORM maps."""
    ensure_textures()
    maps = TEXTURES[texture_key]
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.location = (0, 0)
    out.location = (320, 0)
    nt.links.new(bsdf.outputs[0], out.inputs[0])

    albedo = nt.nodes.new("ShaderNodeTexImage")
    albedo.image = _load_image(maps["albedo"], False)
    albedo.location = (-620, 220)
    nt.links.new(albedo.outputs["Color"], bsdf.inputs["Base Color"])

    ntex = nt.nodes.new("ShaderNodeTexImage")
    ntex.image = _load_image(maps["normal"], True)
    ntex.location = (-620, -40)
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nmap.location = (-300, -40)
    nmap.inputs["Strength"].default_value = 1.15
    nt.links.new(ntex.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])

    orm = nt.nodes.new("ShaderNodeTexImage")
    orm.image = _load_image(maps["orm"], True)
    orm.location = (-620, -280)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    sep.location = (-300, -280)
    nt.links.new(orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])

    occ = nt.nodes.new("ShaderNodeGroup")
    occ.node_tree = _gltf_occlusion_group()
    occ.location = (0, -280)
    nt.links.new(sep.outputs["Red"], occ.inputs["Occlusion"])

    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if emission is not None:
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (emission[0], emission[1], emission[2], 1.0)
        if "Emission Strength" in bsdf.inputs:
            bsdf.inputs["Emission Strength"].default_value = emission_strength
    mat["texture_key"] = texture_key
    return mat


def link_object(obj, collection=None):
    col = collection or bpy.context.scene.collection
    if obj.name not in col.objects:
        col.objects.link(obj)
    return obj


def new_mesh_object(name, verts, faces, material=None, smooth=True):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    mesh.validate(clean_customdata=False)
    obj = bpy.data.objects.new(name, mesh)
    link_object(obj)
    if material:
        obj.data.materials.append(material)
    if smooth:
        for poly in mesh.polygons:
            poly.use_smooth = True
    recalc_outward(obj)
    return obj


def recalc_outward(obj):
    mesh = obj.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    volume = 0.0
    for face in bm.faces:
        volume += face.calc_center_median().dot(face.normal) * face.calc_area()
    if volume < 0.0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()


def shade_smooth(obj):
    for poly in obj.data.polygons:
        poly.use_smooth = True


def add_bevel(obj, width=0.03, segments=2, angle=30.0):
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segments
    mod.limit_method = "ANGLE"
    mod.angle_limit = math.radians(angle)
    mod.harden_normals = False
    return mod


def add_subsurf(obj, levels=1):
    mod = obj.modifiers.new("Subsurf", "SUBSURF")
    mod.levels = levels
    mod.render_levels = levels
    return mod


def apply_modifiers(obj):
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    for mod in list(obj.modifiers):
        try:
            bpy.ops.object.modifier_apply(modifier=mod.name)
        except Exception:
            pass
    obj.select_set(False)


def unwrap(obj):
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    try:
        bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.02)
    except Exception:
        bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")
    obj.select_set(False)


def unwrap_hull_by_height(obj, u_repeat=3.0):
    """Side-aware hull UVs. V follows height so the boot-top stays horizontal.
    Port and starboard use separate U islands so painted names read correctly
    from outside, and the stern/bow caps sample a blank strip."""
    mesh = obj.data
    if not mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap")
    uv_layer = mesh.uv_layers.active.data
    xs = [v.co.x for v in mesh.vertices]
    ys = [v.co.y for v in mesh.vertices]
    zs = [v.co.z for v in mesh.vertices]
    xmin, xmax = min(xs), max(xs)
    ymin, ymax = min(ys), max(ys)
    zmin, zmax = min(zs), max(zs)
    dx = max(1e-5, xmax - xmin)
    dy = max(1e-5, ymax - ymin)
    dz = max(1e-5, zmax - zmin)
    for poly in mesh.polygons:
        n = poly.normal
        center = Vector((0.0, 0.0, 0.0))
        for vi in poly.vertices:
            center += mesh.vertices[vi].co
        center /= max(1, len(poly.vertices))
        end_cap = abs(n.y) > 0.86 and (center.y < ymin + dy * 0.06 or center.y > ymax - dy * 0.06)
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            along = (co.y - ymin) / dy
            if end_cap:
                u = 0.972 + ((co.x - xmin) / dx) * 0.024
            elif u_repeat <= 1.01:
                # Cargo hull texture is painted as port | starboard islands.
                side_u = along * 0.46
                u = (0.52 + side_u) if n.x >= 0.0 else (0.02 + side_u)
            else:
                u = along * u_repeat
            v = (co.z - zmin) / dz
            uv_layer[li].uv = (u, v)


def unwrap_cube(obj, scale=1.0):
    mesh = obj.data
    if not mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap")
    uv_layer = mesh.uv_layers.active.data
    xs = [v.co.x for v in mesh.vertices] or [0.0]
    ys = [v.co.y for v in mesh.vertices] or [0.0]
    zs = [v.co.z for v in mesh.vertices] or [0.0]
    xmin, xmax = min(xs), max(xs)
    ymin, ymax = min(ys), max(ys)
    zmin, zmax = min(zs), max(zs)
    dx = max(1e-5, xmax - xmin)
    dy = max(1e-5, ymax - ymin)
    dz = max(1e-5, zmax - zmin)
    for poly in mesh.polygons:
        n = poly.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            if az >= ax and az >= ay:
                uv_layer[li].uv = ((co.x - xmin) / dx * scale, (co.y - ymin) / dy * scale)
            elif ax >= ay:
                uv_layer[li].uv = ((co.y - ymin) / dy * scale, (co.z - zmin) / dz * scale)
            else:
                uv_layer[li].uv = ((co.x - xmin) / dx * scale, (co.z - zmin) / dz * scale)


def add_box(name, size, location, material, rotation=(0.0, 0.0, 0.0), bevel=0.02):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=location, rotation=rotation)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    if material:
        obj.data.materials.append(material)
    if bevel > 0:
        add_bevel(obj, width=min(bevel, min(size) * 0.22), segments=2)
        apply_modifiers(obj)
    shade_smooth(obj)
    unwrap_cube(obj, scale=0.35)
    return obj


def add_cylinder(name, radius, depth, location, material, rotation=(0.0, 0.0, 0.0), verts=16, bevel=0.0):
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=verts, radius=radius, depth=depth, location=location, rotation=rotation
    )
    obj = bpy.context.active_object
    obj.name = name
    if material:
        obj.data.materials.append(material)
    if bevel > 0:
        add_bevel(obj, width=bevel, segments=2)
        apply_modifiers(obj)
    shade_smooth(obj)
    unwrap_cube(obj, scale=0.55)
    return obj


def add_cone(name, r1, r2, depth, location, material, rotation=(0.0, 0.0, 0.0), verts=16):
    bpy.ops.mesh.primitive_cone_add(
        vertices=verts, radius1=r1, radius2=r2, depth=depth, location=location, rotation=rotation
    )
    obj = bpy.context.active_object
    obj.name = name
    if material:
        obj.data.materials.append(material)
    shade_smooth(obj)
    unwrap_cube(obj, scale=0.55)
    return obj


def add_sphere(name, radius, location, material, segments=16, rings=10, scale=None):
    bpy.ops.mesh.primitive_uv_sphere_add(
        segments=segments, ring_count=rings, radius=radius, location=location
    )
    obj = bpy.context.active_object
    obj.name = name
    if scale:
        obj.scale = scale
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if material:
        obj.data.materials.append(material)
    shade_smooth(obj)
    unwrap_cube(obj, scale=0.7)
    return obj


def add_torus(name, major, minor, location, material, rotation=(0.0, 0.0, 0.0), major_seg=18, minor_seg=8):
    bpy.ops.mesh.primitive_torus_add(
        major_radius=major,
        minor_radius=minor,
        major_segments=major_seg,
        minor_segments=minor_seg,
        location=location,
        rotation=rotation,
    )
    obj = bpy.context.active_object
    obj.name = name
    if material:
        obj.data.materials.append(material)
    shade_smooth(obj)
    unwrap_cube(obj, scale=0.8)
    return obj


def add_empty(name, location, parent=None):
    obj = bpy.data.objects.new(name, None)
    obj.empty_display_size = 0.25
    obj.location = location
    link_object(obj)
    if parent:
        obj.parent = parent
    return obj


def parent_keep(child, parent):
    mw = child.matrix_world.copy()
    child.parent = parent
    child.matrix_world = mw


def join_meshes(name, objects, material=None):
    meshes = [obj for obj in objects if obj and obj.type == "MESH"]
    if not meshes:
        return None
    bpy.ops.object.select_all(action="DESELECT")
    for obj in meshes:
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        apply_modifiers(obj)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in meshes:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    joined = bpy.context.active_object
    joined.name = name
    if material and not joined.data.materials:
        joined.data.materials.append(material)
    joined.select_set(False)
    return joined


def join_static_by_material(keep_names):
    keep = set(keep_names)
    groups = {}
    for obj in list(bpy.context.scene.objects):
        if obj.type != "MESH":
            continue
        if obj.name in keep or (obj.parent and obj.parent.name in keep):
            continue
        key = tuple(slot.material.name if slot.material else "" for slot in obj.material_slots) or ("",)
        groups.setdefault(key, []).append(obj)
    for i, objs in enumerate(groups.values()):
        if len(objs) > 1:
            join_meshes(f"joined_{i}", objs)


def loft_closed(name, rings, material, cap=True, smooth=True):
    if len(rings) < 2:
        raise ValueError("Need at least two rings to loft " + name)
    n = len(rings[0])
    verts = []
    for ring in rings:
        if len(ring) != n:
            raise ValueError("Ring vertex count mismatch in " + name)
        verts.extend(ring)
    faces = []
    for i in range(len(rings) - 1):
        for j in range(n):
            jn = (j + 1) % n
            a = i * n + j
            b = i * n + jn
            c = (i + 1) * n + jn
            d = (i + 1) * n + j
            faces.append((a, d, c, b))
    if cap:
        for j in range(1, n - 1):
            faces.append((0, j + 1, j))
        base = (len(rings) - 1) * n
        for j in range(1, n - 1):
            faces.append((base, base + j, base + j + 1))
    obj = new_mesh_object(name, verts, faces, material, smooth=smooth)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    unwrap_hull_by_height(obj)
    open_edges = 0
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    open_edges = sum(1 for e in bm.edges if not e.is_manifold)
    bm.free()
    if open_edges:
        print(f"WARNING {name} has {open_edges} non-manifold edges")
    else:
        print(f"{name} is closed")
    return obj


def ship_section(half_beam, y_bottom, y_top, flare, z_or_y, bow_factor=0.0, bulb=0.0):
    """Closed station loop in Blender space. y_or_z is Blender Y."""
    y = z_or_y
    mid = 0.95
    lower = [
        (0.00, 0.00),
        (0.28, 0.02),
        (0.52, 0.08),
        (0.74, 0.20),
        (0.88, 0.38),
        (0.96, 0.58),
        (1.00, 0.80),
        (1.00, 1.00),
    ]
    right = []
    for w, h in lower:
        width = w
        if bow_factor > 0 and w > 0:
            width = w + (pow(h, 0.62) - w) * bow_factor * 0.55
        x = half_beam * width
        z = y_bottom + (mid - y_bottom) * h
        if bulb > 0 and h < 0.55:
            x += bulb * (1.0 - h / 0.55) * 0.35
            z -= bulb * 0.18 * (1.0 - h)
        right.append((x, y, z))
    for k in range(1, 5):
        h = k / 4.0
        x = half_beam + (flare - half_beam) * h
        z = mid + (y_top - mid) * h
        right.append((x, y, z))
    # deck from starboard gunwale to port, slightly crowned
    deck = []
    for t in (0.66, 0.33, 0.0, -0.33, -0.66):
        deck.append((flare * t, y, y_top + 0.04 * (1.0 - abs(t))))
    port = [(-p[0], p[1], p[2]) for p in reversed(right[:-1])]
    return port + right + deck


def skiff_section(half_beam, y_bottom, y_top, flare, floor, y):
    right = [
        (0.00, y, y_bottom),
        (half_beam * 0.38, y, y_bottom + (y_top - y_bottom) * 0.16),
        (half_beam * 0.72, y, y_bottom + (y_top - y_bottom) * 0.36),
        (half_beam * 0.94, y, y_bottom + (y_top - y_bottom) * 0.55),
        ((half_beam + flare) * 0.52, y, y_bottom + (y_top - y_bottom) * 0.78),
        (flare, y, y_top),
    ]
    wall = min(0.14, flare * 0.28)
    inner = [
        (flare - wall * 0.4, y, y_top - 0.02),
        (flare - wall, y, floor),
        (0.0, y, floor - 0.02),
        (-(flare - wall), y, floor),
        (-(flare - wall * 0.4), y, y_top - 0.02),
    ]
    port = [(-p[0], p[1], p[2]) for p in reversed(right[:-1])]
    return port + right + inner


def paint_hull_vertex_colors(obj, bands, boot_bottom=0.88, boot_top=1.16):
    """Keep one closed hull mesh and paint antifouling / boot-top / topside / deck."""
    mesh = obj.data
    attr = mesh.color_attributes.get("Col") or mesh.color_attributes.new(
        name="Col", type="FLOAT_COLOR", domain="CORNER"
    )
    for poly in mesh.polygons:
        z = sum(mesh.vertices[i].co.z for i in poly.vertices) / len(poly.vertices)
        ny = abs(poly.normal.z)
        if ny > 0.72 and z > boot_top:
            color = bands[3]
        elif z < boot_bottom:
            color = bands[0]
        elif z < boot_top:
            color = bands[1]
        else:
            color = bands[2]
        for li in poly.loop_indices:
            attr.data[li].color = (color[0], color[1], color[2], 1.0)
    mesh.materials.clear()
    mat = make_material(obj.name + "_paint", (1.0, 1.0, 1.0), metallic=0.38, roughness=0.48)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    attr_node = nt.nodes.new("ShaderNodeAttribute")
    attr_node.attribute_name = "Col"
    nt.links.new(attr_node.outputs["Color"], bsdf.inputs["Base Color"])
    mesh.materials.append(mat)


def make_container(name, location, materials, color_index=0):
    mat = materials[color_index % len(materials)]
    body = add_box(name, (2.44, 6.06, 2.59), location, mat, bevel=0.035)
    # Raised corrugation strips, joined into the container body later.
    ribs = [body]
    for i, yoff in enumerate((-2.4, -1.6, -0.8, 0.0, 0.8, 1.6, 2.4)):
        rib = add_box(
            f"{name}_rib_{i}",
            (2.50, 0.10, 2.22),
            (location[0], location[1] + yoff, location[2]),
            mat,
            bevel=0.0,
        )
        ribs.append(rib)
    steel = make_pbr_material("container_casting", "gunmetal", metallic=0.82, roughness=0.38)
    for sx in (-1.14, 1.14):
        for sy in (-2.92, 2.92):
            for sz in (-1.18, 1.18):
                cast = add_box(
                    f"{name}_cast",
                    (0.16, 0.16, 0.16),
                    (location[0] + sx, location[1] + sy, location[2] + sz),
                    steel,
                    bevel=0.012,
                )
                ribs.append(cast)
    body = join_meshes(name, ribs[:8], mat)
    if body:
        unwrap_cube(body, scale=1.0)
    return ribs


def make_handrail(name, points, material, radius=0.025):
    objs = []
    for i in range(len(points) - 1):
        a = Vector(points[i])
        b = Vector(points[i + 1])
        mid = (a + b) * 0.5
        direction = b - a
        length = direction.length
        if length < 1e-4:
            continue
        bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=radius, depth=length, location=mid)
        obj = bpy.context.active_object
        obj.name = f"{name}_{i}"
        obj.rotation_mode = "QUATERNION"
        obj.rotation_quaternion = direction.to_track_quat("Z", "Y")
        if material:
            obj.data.materials.append(material)
        shade_smooth(obj)
        unwrap_cube(obj, scale=1.2)
        objs.append(obj)
        post = add_cylinder(f"{name}_post_{i}", radius * 1.15, 0.92, (a.x, a.y, a.z - 0.46), material, verts=8)
        objs.append(post)
    return objs


def finalize_meshes():
    for obj in list(bpy.context.scene.objects):
        if obj.type != "MESH":
            continue
        apply_modifiers(obj)
        recalc_outward(obj)
        shade_smooth(obj)
        # Triangulate so glTF can compute tangents for normal maps.
        mesh = obj.data
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        if "hull-continuous" in obj.name:
            unwrap_hull_by_height(obj, u_repeat=1.0 if "cargo" in obj.name else 1.6)
        elif obj.name.startswith("nameplate"):
            pass
        else:
            unwrap_cube(obj, scale=1.0)


def export_glb(filename):
    os.makedirs(MODELS_DIR, exist_ok=True)
    path = os.path.join(MODELS_DIR, filename)
    finalize_meshes()
    export_kwargs = dict(
        filepath=path,
        export_format="GLB",
        export_apply=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
        export_image_format="JPEG",
        export_jpeg_quality=86,
        export_yup=True,
        export_cameras=False,
        export_lights=False,
        export_extras=False,
    )
    try:
        bpy.ops.export_scene.gltf(**export_kwargs)
    except TypeError:
        export_kwargs.pop("export_tangents", None)
        export_kwargs.pop("export_jpeg_quality", None)
        bpy.ops.export_scene.gltf(**export_kwargs)
    size_kb = os.path.getsize(path) / 1024.0
    print(f"Exported {path} ({size_kb:.1f} KB)")
    return path


def render_preview(filename, camera_loc, look_at, lens=35):
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    scene = bpy.context.scene
    cam_data = bpy.data.cameras.new("PreviewCam")
    cam_data.lens = lens
    cam = bpy.data.objects.new("PreviewCam", cam_data)
    link_object(cam)
    cam.location = camera_loc
    direction = Vector(look_at) - Vector(camera_loc)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam

    sun = bpy.data.lights.new("Sun", "SUN")
    sun.energy = 4.2
    sun.angle = math.radians(8)
    sun_obj = bpy.data.objects.new("Sun", sun)
    sun_obj.rotation_euler = (math.radians(48), math.radians(15), math.radians(35))
    link_object(sun_obj)

    fill = bpy.data.lights.new("Fill", "AREA")
    fill.energy = 250
    fill.size = 18
    fill_obj = bpy.data.objects.new("Fill", fill)
    fill_obj.location = (-12, 10, 9)
    link_object(fill_obj)

    scene.render.resolution_x = 1280
    scene.render.resolution_y = 720
    scene.render.filepath = os.path.join(PREVIEW_DIR, filename)
    scene.render.image_settings.file_format = "PNG"
    scene.render.film_transparent = False
    try:
        scene.render.engine = "BLENDER_EEVEE_NEXT"
    except Exception:
        try:
            scene.render.engine = "BLENDER_EEVEE"
        except Exception:
            scene.render.engine = "CYCLES"
            scene.cycles.samples = 32
    try:
        scene.cycles.device = "GPU"
    except Exception:
        pass
    bpy.ops.render.render(write_still=True)
    print("Preview", scene.render.filepath)
