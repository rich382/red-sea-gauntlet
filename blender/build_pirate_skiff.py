# Somali fast-attack panga skiff with weathered PBR textures.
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
    make_pbr_material,
    parent_keep,
    render_preview,
    reset_scene,
    skiff_section,
    unwrap_cube,
    unwrap_hull_by_height,
)


def crew(name, loc, vest, skin, pants, rifle=False, cap=False):
    add_cylinder(name + "_boot_l", 0.055, 0.12, (loc[0] - 0.08, loc[1] - 0.02, loc[2] + 0.06), pants, verts=8)
    add_cylinder(name + "_boot_r", 0.055, 0.12, (loc[0] + 0.08, loc[1] + 0.00, loc[2] + 0.06), pants, verts=8)
    add_cylinder(name + "_leg_l", 0.058, 0.56, (loc[0] - 0.08, loc[1], loc[2] + 0.34), pants, verts=10)
    add_cylinder(name + "_leg_r", 0.058, 0.56, (loc[0] + 0.08, loc[1] + 0.02, loc[2] + 0.34), pants, verts=10)
    add_box(name + "_hips", (0.32, 0.18, 0.16), (loc[0], loc[1], loc[2] + 0.64), pants, bevel=0.03)
    add_box(name + "_torso", (0.36, 0.20, 0.48), (loc[0], loc[1], loc[2] + 0.94), vest, bevel=0.045)
    add_box(name + "_vest", (0.38, 0.22, 0.28), (loc[0], loc[1] - 0.01, loc[2] + 0.98), vest, bevel=0.03)
    add_sphere(name + "_shoulder_l", 0.075, (loc[0] - 0.20, loc[1], loc[2] + 1.12), vest, segments=10, rings=8)
    add_sphere(name + "_shoulder_r", 0.075, (loc[0] + 0.20, loc[1], loc[2] + 1.12), vest, segments=10, rings=8)
    add_box(name + "_pouch", (0.12, 0.07, 0.14), (loc[0] + 0.13, loc[1] - 0.11, loc[2] + 0.86), vest, bevel=0.012)
    add_box(name + "_pouch_b", (0.11, 0.07, 0.11), (loc[0] - 0.12, loc[1] - 0.11, loc[2] + 0.82), vest, bevel=0.012)
    add_cylinder(name + "_neck", 0.048, 0.10, (loc[0], loc[1], loc[2] + 1.22), skin, verts=10)
    add_sphere(name + "_head", 0.132, (loc[0], loc[1], loc[2] + 1.36), skin, segments=16, rings=12)
    add_cylinder(name + "_arm_l", 0.042, 0.38, (loc[0] - 0.24, loc[1] - 0.02, loc[2] + 0.90), skin, rotation=(math.radians(16), 0, math.radians(14)), verts=10)
    add_cylinder(name + "_arm_r", 0.042, 0.38, (loc[0] + 0.24, loc[1] - 0.08, loc[2] + 0.90), skin, rotation=(math.radians(20), 0, math.radians(-16)), verts=10)
    add_sphere(name + "_hand_l", 0.038, (loc[0] - 0.30, loc[1] - 0.08, loc[2] + 0.72), skin, segments=8, rings=6)
    add_sphere(name + "_hand_r", 0.038, (loc[0] + 0.30, loc[1] - 0.16, loc[2] + 0.72), skin, segments=8, rings=6)
    if cap:
        add_sphere(name + "_cap", 0.16, (loc[0], loc[1] + 0.01, loc[2] + 1.40), vest, segments=12, rings=8, scale=(1.08, 1.12, 0.48))
        add_box(name + "_brim", (0.24, 0.18, 0.025), (loc[0], loc[1] - 0.14, loc[2] + 1.34), vest, bevel=0.004)
    else:
        add_torus(name + "_shemagh", 0.155, 0.05, (loc[0], loc[1], loc[2] + 1.24), vest, major_seg=14, minor_seg=7)
        add_box(name + "_wrap", (0.22, 0.16, 0.10), (loc[0], loc[1] + 0.02, loc[2] + 1.42), vest, bevel=0.02)
    if rifle:
        gun = make_pbr_material("gun", "gunmetal", metallic=0.8, roughness=0.35)
        add_box(name + "_rifle", (0.06, 0.78, 0.08), (loc[0] + 0.24, loc[1] - 0.28, loc[2] + 0.96), gun, bevel=0.008)
        add_cylinder(name + "_barrel", 0.016, 0.42, (loc[0] + 0.24, loc[1] - 0.82, loc[2] + 0.98), gun, rotation=(math.radians(90), 0, 0), verts=8)
        add_box(name + "_stock", (0.05, 0.16, 0.10), (loc[0] + 0.24, loc[1] + 0.16, loc[2] + 0.94), gun, bevel=0.006)


def outboard(name, x):
    motor = make_pbr_material("outboard", "outboard", metallic=0.72, roughness=0.32)
    dark = make_pbr_material("outboard_dark", "gunmetal", metallic=0.82, roughness=0.30)
    chrome = make_pbr_material("prop", "chrome", metallic=0.92, roughness=0.22)
    cowling = add_box(name + "_cowling", (0.40, 0.70, 0.52), (x, 3.78, 1.44), motor, bevel=0.08)
    unwrap_cube(cowling, 0.8)
    add_box(name + "_cowl_top", (0.34, 0.58, 0.12), (x, 3.78, 1.74), motor, bevel=0.04)
    add_cylinder(name + "_cowl_nose", 0.16, 0.22, (x, 3.52, 1.48), motor, rotation=(math.radians(90), 0, 0), verts=12)
    add_box(name + "_badge", (0.22, 0.02, 0.08), (x, 3.42, 1.52), chrome, bevel=0.0)
    add_cylinder(name + "_shaft", 0.085, 1.08, (x, 3.88, 0.62), dark, verts=12)
    add_box(name + "_bracket", (0.34, 0.38, 0.30), (x, 3.50, 1.14), dark, bevel=0.02)
    add_box(name + "_clamp", (0.28, 0.16, 0.22), (x, 3.38, 1.22), dark, bevel=0.015)
    add_cylinder(name + "_gear", 0.12, 0.30, (x, 3.92, 0.12), dark, rotation=(math.radians(90), 0, 0), verts=12)
    add_box(name + "_cavplate", (0.28, 0.22, 0.03), (x, 3.92, 0.24), dark, bevel=0.005)
    add_torus(name + "_guard", 0.20, 0.018, (x, 4.04, 0.10), chrome, rotation=(math.radians(90), 0, 0), major_seg=14, minor_seg=6)
    add_torus(name + "_prop", 0.15, 0.022, (x, 4.02, 0.10), chrome, rotation=(math.radians(90), 0, 0), major_seg=12, minor_seg=6)
    add_box(name + "_skeg", (0.04, 0.16, 0.18), (x, 3.96, -0.02), dark, bevel=0.005)


def build():
    reset_scene()
    hull_mat = make_pbr_material("panga_hull", "skiff_hull", metallic=0.08, roughness=0.46)
    accent = make_pbr_material("panga_accent", "skiff_hull", metallic=0.10, roughness=0.40)
    wood = make_pbr_material("skiff_wood", "wood", metallic=0.04, roughness=0.78)
    rubber = make_pbr_material("rub_rail", "rubber", metallic=0.12, roughness=0.58)
    jerry = make_pbr_material("jerry", "red_paint", metallic=0.22, roughness=0.42)
    metal = make_pbr_material("skiff_metal", "gunmetal", metallic=0.82, roughness=0.34)
    vest = make_pbr_material("crew_vest", "cloth_tan", metallic=0.02, roughness=0.78)
    vest_b = make_pbr_material("crew_vest_b", "cloth_olive", metallic=0.02, roughness=0.78)
    vest_c = make_pbr_material("crew_vest_c", "cloth_brown", metallic=0.02, roughness=0.78)
    skin = make_material("crew_skin", (0.42, 0.27, 0.18), metallic=0.0, roughness=0.62)
    pants = make_pbr_material("pants", "cloth_pants", metallic=0.02, roughness=0.82)
    alu = make_pbr_material("ladder", "chrome", metallic=0.9, roughness=0.28)
    rope = make_material("rope", (0.55, 0.46, 0.28), roughness=0.88)

    stations = [
        {"z": -3.50, "half": 1.15, "flare": 1.28, "yb": -0.46, "yt": 1.32, "floor": 1.32},
        {"z": -3.32, "half": 1.16, "flare": 1.29, "yb": -0.48, "yt": 1.32, "floor": 1.04},
        {"z": -2.40, "half": 1.22, "flare": 1.36, "yb": -0.52, "yt": 1.34, "floor": 1.04},
        {"z": -1.60, "half": 1.26, "flare": 1.40, "yb": -0.54, "yt": 1.36, "floor": 1.04},
        {"z": -0.40, "half": 1.25, "flare": 1.40, "yb": -0.52, "yt": 1.38, "floor": 1.05},
        {"z": 0.60, "half": 1.22, "flare": 1.38, "yb": -0.50, "yt": 1.40, "floor": 1.06},
        {"z": 1.60, "half": 1.08, "flare": 1.28, "yb": -0.44, "yt": 1.45, "floor": 1.10},
        {"z": 2.40, "half": 0.90, "flare": 1.14, "yb": -0.34, "yt": 1.50, "floor": 1.14},
        {"z": 3.00, "half": 0.70, "flare": 0.92, "yb": -0.18, "yt": 1.58, "floor": 1.22},
        {"z": 3.20, "half": 0.63, "flare": 0.85, "yb": -0.10, "yt": 1.60, "floor": 1.60},
        {"z": 3.90, "half": 0.40, "flare": 0.60, "yb": 0.04, "yt": 1.68, "floor": 1.68},
        {"z": 4.90, "half": 0.06, "flare": 0.11, "yb": 0.36, "yt": 1.78, "floor": 1.78},
    ]
    rings = [skiff_section(s["half"], s["yb"], s["yt"], s["flare"], s["floor"], -s["z"]) for s in stations]
    hull = loft_closed("skiff-hull-continuous", rings, hull_mat, cap=True, smooth=True)
    unwrap_hull_by_height(hull, u_repeat=1.6)

    for side in (-1, 1):
        add_box("rub", (0.08, 7.7, 0.09), (side * 1.35, 0.15, 1.38), rubber, bevel=0.015)
        add_box("rub_transom", (1.22, 0.08, 0.09), (side * 0.62, 3.52, 1.34), rubber, bevel=0.01)

    add_box("deck_planks", (2.15, 6.4, 0.05), (0.0, 0.15, 1.08), wood, bevel=0.008)
    for bz, bw in ((2.0, 2.18), (0.0, 2.32), (-1.75, 2.02)):
        add_box("thwart", (bw, 0.40, 0.12), (0.0, bz, 1.22), wood, bevel=0.015)

    add_box("fuel_a", (0.26, 0.36, 0.48), (-0.62, 0.95, 1.36), jerry, bevel=0.02)
    add_box("fuel_b", (0.26, 0.36, 0.48), (-0.28, 0.95, 1.36), jerry, bevel=0.02)
    drum = add_cylinder("fuel_drum", 0.22, 0.64, (0.58, 0.85, 1.42), jerry, verts=14)
    unwrap_cube(drum, 0.9)
    add_torus("rope_coil", 0.18, 0.035, (0.62, -0.15, 1.18), rope, major_seg=14, minor_seg=6)
    add_torus("rope_coil_b", 0.14, 0.03, (0.62, -0.15, 1.24), rope, major_seg=12, minor_seg=6)

    motor_l = add_empty("motor_L", (-0.48, 3.70, 1.20))
    motor_r = add_empty("motor_R", (0.48, 3.70, 1.20))
    outboard("outboard_L", -0.48)
    outboard("outboard_R", 0.48)
    for obj in list(bpy_objects_prefixed("outboard_L")):
        parent_keep(obj, motor_l)
    for obj in list(bpy_objects_prefixed("outboard_R")):
        parent_keep(obj, motor_r)

    crew("helm", (0.22, 2.25, 1.08), vest, skin, pants, False, True)
    crew("bow", (0.0, -1.65, 1.12), vest_b, skin, pants, False, False)
    crew("rpg", (0.45, 0.45, 1.08), vest_c, skin, pants, True, True)

    gun = add_empty("gunPivot", (0.0, -2.75, 1.98))
    post = add_cylinder("hmg_post", 0.07, 0.62, (0.0, -2.75, 1.68), metal, verts=10)
    pintle = add_cylinder("hmg_pintle", 0.11, 0.10, (0.0, -2.75, 1.98), metal, verts=10)
    body = add_box("hmg_body", (0.16, 0.72, 0.20), (0.0, -2.95, 1.98), metal, bevel=0.015)
    barrel = add_cylinder("hmg_barrel", 0.035, 1.45, (0.0, -3.70, 2.00), metal, rotation=(math.radians(90), 0, 0), verts=10)
    jacket = add_cylinder("hmg_jacket", 0.055, 0.55, (0.0, -3.28, 2.00), metal, rotation=(math.radians(90), 0, 0), verts=10)
    ammo = add_box("hmg_ammo", (0.22, 0.28, 0.18), (-0.22, -2.90, 1.92), make_pbr_material("ammo", "gunmetal", roughness=0.55), bevel=0.015)
    for part in (post, pintle, body, barrel, jacket, ammo):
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
