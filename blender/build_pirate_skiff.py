# Somali fast-attack panga skiff for RED SEA GAUNTLET.
# Run: blender --background --python blender/build_pirate_skiff.py

import math
import os
import sys

sys.path.append(os.path.dirname(__file__))
from lib_mesh import (  # noqa: E402
    add_box,
    add_cylinder,
    add_empty,
    add_sphere,
    add_torus,
    export_glb,
    loft_closed,
    make_material,
    render_preview,
    reset_scene,
    skiff_section,
)


def crew(name, loc, vest, skin, rifle=False):
    add_cylinder(name + "_legs", 0.13, 0.62, (loc[0], loc[1], loc[2] + 0.31), make_material("pants", (0.14, 0.16, 0.19), roughness=0.82), verts=10)
    add_box(name + "_torso", (0.38, 0.22, 0.52), (loc[0], loc[1], loc[2] + 0.88), vest, bevel=0.03)
    add_sphere(name + "_head", 0.15, (loc[0], loc[1], loc[2] + 1.28), skin, segments=12, rings=8)
    if rifle:
        add_box(name + "_rifle", (0.07, 0.78, 0.09), (loc[0] + 0.20, loc[1] - 0.28, loc[2] + 0.92), make_material("gun", (0.08, 0.09, 0.10), metallic=0.8, roughness=0.35), bevel=0.01)


def outboard(name, x):
    motor = make_material("outboard", (0.08, 0.09, 0.11), metallic=0.78, roughness=0.32)
    chrome = make_material("prop", (0.72, 0.75, 0.78), metallic=0.92, roughness=0.22)
    add_box(name + "_cowling", (0.40, 0.70, 0.52), (x, 3.78, 1.38), motor, bevel=0.04)
    add_cylinder(name + "_shaft", 0.09, 1.05, (x, 3.86, 0.62), motor, verts=10)
    add_box(name + "_bracket", (0.32, 0.36, 0.28), (x, 3.52, 1.12), motor, bevel=0.02)
    add_cylinder(name + "_gear", 0.11, 0.28, (x, 3.90, 0.12), motor, rotation=(math.radians(90), 0, 0), verts=10)
    add_torus(name + "_prop", 0.16, 0.025, (x, 4.02, 0.10), chrome, rotation=(math.radians(90), 0, 0), major_seg=12, minor_seg=6)


def build():
    reset_scene()
    hull_mat = make_material("panga_fiberglass", (0.78, 0.82, 0.84), metallic=0.08, roughness=0.42)
    accent = make_material("panga_accent", (0.12, 0.42, 0.46), metallic=0.10, roughness=0.40)
    wood = make_material("skiff_wood", (0.38, 0.27, 0.16), metallic=0.04, roughness=0.78)
    rubber = make_material("rub_rail", (0.08, 0.09, 0.10), metallic=0.18, roughness=0.55)
    jerry = make_material("jerry", (0.72, 0.14, 0.12), metallic=0.22, roughness=0.42)
    metal = make_material("skiff_metal", (0.12, 0.13, 0.15), metallic=0.82, roughness=0.34)
    vest = make_material("crew_vest", (0.22, 0.16, 0.12), metallic=0.05, roughness=0.74)
    skin = make_material("crew_skin", (0.42, 0.27, 0.18), metallic=0.0, roughness=0.62)
    alu = make_material("ladder", (0.78, 0.82, 0.86), metallic=0.9, roughness=0.28)

    stations = [
        {"z": -3.50, "half": 1.15, "flare": 1.28, "yb": -0.22, "yt": 1.32, "floor": 1.32},
        {"z": -3.32, "half": 1.16, "flare": 1.29, "yb": -0.225, "yt": 1.32, "floor": 1.04},
        {"z": -1.60, "half": 1.26, "flare": 1.40, "yb": -0.26, "yt": 1.36, "floor": 1.04},
        {"z": 0.60, "half": 1.22, "flare": 1.38, "yb": -0.24, "yt": 1.40, "floor": 1.06},
        {"z": 2.40, "half": 0.90, "flare": 1.14, "yb": -0.14, "yt": 1.50, "floor": 1.14},
        {"z": 3.00, "half": 0.70, "flare": 0.92, "yb": -0.04, "yt": 1.58, "floor": 1.22},
        {"z": 3.20, "half": 0.63, "flare": 0.85, "yb": -0.01, "yt": 1.60, "floor": 1.60},
        {"z": 3.90, "half": 0.40, "flare": 0.60, "yb": 0.10, "yt": 1.68, "floor": 1.68},
        {"z": 4.90, "half": 0.06, "flare": 0.11, "yb": 0.42, "yt": 1.78, "floor": 1.78},
    ]
    rings = [skiff_section(s["half"], s["yb"], s["yt"], s["flare"], s["floor"], -s["z"]) for s in stations]
    hull = loft_closed("skiff-hull-continuous", rings, hull_mat, cap=True, smooth=True)
    from lib_mesh import paint_hull_vertex_colors
    paint_hull_vertex_colors(
        hull,
        [
            (0.78, 0.82, 0.84),
            (0.12, 0.42, 0.46),
            (0.70, 0.74, 0.76),
            (0.38, 0.27, 0.16),
        ],
        boot_bottom=1.18,
        boot_top=1.32,
    )

    # Rub rail following sheer
    for side in (-1, 1):
        add_box("rub", (0.07, 7.6, 0.08), (side * 1.34, 0.15, 1.38), rubber, bevel=0.01)

    for bz, bw in ((2.0, 2.18), (0.0, 2.32), (-1.75, 2.02)):
        add_box("thwart", (bw, 0.40, 0.12), (0.0, bz, 1.22), wood, bevel=0.015)

    add_box("fuel_a", (0.26, 0.36, 0.48), (-0.62, 0.95, 1.36), jerry, bevel=0.02)
    add_box("fuel_b", (0.26, 0.36, 0.48), (-0.28, 0.95, 1.36), jerry, bevel=0.02)
    add_box("fuel_drum", (0.42, 0.42, 0.62), (0.55, 0.85, 1.42), jerry, bevel=0.04)

    motor_l = add_empty("motor_L", (-0.48, 3.70, 1.20))
    motor_r = add_empty("motor_R", (0.48, 3.70, 1.20))
    outboard("outboard_L", -0.48)
    outboard("outboard_R", 0.48)
    from lib_mesh import parent_keep
    for obj in list(bpy_objects_prefixed("outboard_L")):
        parent_keep(obj, motor_l)
    for obj in list(bpy_objects_prefixed("outboard_R")):
        parent_keep(obj, motor_r)

    crew("helm", (0.22, 2.25, 1.08), vest, skin, False)
    crew("bow", (0.0, -1.65, 1.12), vest, skin, False)
    crew("rpg", (0.45, 0.45, 1.08), vest, skin, True)

    gun = add_empty("gunPivot", (0.0, -2.75, 1.98))
    post = add_cylinder("hmg_post", 0.07, 0.62, (0.0, -2.75, 1.68), metal, verts=10)
    body = add_box("hmg_body", (0.16, 0.72, 0.20), (0.0, -2.95, 1.98), metal, bevel=0.015)
    barrel = add_cylinder("hmg_barrel", 0.035, 1.45, (0.0, -3.70, 2.00), metal, rotation=(math.radians(90), 0, 0), verts=10)
    ammo = add_box("hmg_ammo", (0.22, 0.28, 0.18), (-0.22, -2.90, 1.92), make_material("ammo", (0.22, 0.30, 0.18), roughness=0.6), bevel=0.015)
    from lib_mesh import parent_keep
    for part in (post, body, barrel, ammo):
        parent_keep(part, gun)

    add_box("ladder", (0.10, 3.6, 0.08), (-1.38, -0.2, 1.28), alu, bevel=0.01)
    for i, y in enumerate((-1.6, -0.6, 0.4, 1.4)):
        add_box(f"rung_{i}", (0.08, 0.08, 0.42), (-1.38, y, 1.18), alu, bevel=0.0)

    export_glb("pirate-skiff.glb")
    render_preview("pirate-skiff.png", (6.2, 7.4, 3.6), (0.0, 0.4, 1.15), lens=35)


def bpy_objects_prefixed(prefix):
    import bpy
    return [obj for obj in bpy.context.scene.objects if obj.name.startswith(prefix)]


if __name__ == "__main__":
    build()
