# M2 .50 cal deck turret.
# Run: blender --background --python blender/build_turret_50cal.py

import math
import os
import sys

sys.path.append(os.path.dirname(__file__))
from lib_mesh import (  # noqa: E402
    add_box,
    add_cylinder,
    add_empty,
    add_sphere,
    export_glb,
    make_material,
    render_preview,
    reset_scene,
)


def build():
    reset_scene()
    dark = make_material("gunmetal", (0.10, 0.11, 0.13), metallic=0.88, roughness=0.30)
    steel = make_material("parkerized", (0.16, 0.18, 0.16), metallic=0.78, roughness=0.38)
    chrome = make_material("barrel_steel", (0.42, 0.44, 0.46), metallic=0.92, roughness=0.22)
    ammo = make_material("ammo_can", (0.22, 0.30, 0.16), metallic=0.35, roughness=0.55)
    brass = make_material("brass", (0.62, 0.48, 0.18), metallic=0.9, roughness=0.28)

    add_cylinder("pintle_base", 0.42, 0.18, (0.0, 0.0, 0.09), dark, verts=16)
    add_cylinder("pintle", 0.22, 0.78, (0.0, 0.0, 0.52), dark, verts=14)
    for i, ang in enumerate((0.0, 2.094, 4.189)):
        x = math.cos(ang) * 0.55
        y = math.sin(ang) * 0.55
        add_cylinder(f"tripod_{i}", 0.045, 0.95, (x * 0.55, y * 0.55, 0.42), dark, rotation=(math.radians(18) * math.sin(ang), math.radians(18) * math.cos(ang), 0), verts=8)

    swivel = add_empty("swivel", (0.0, 0.0, 0.92))
    shield = add_box("gun_shield", (1.38, 0.10, 0.88), (0.0, -0.32, 1.12), steel, bevel=0.02)
    add_box("shield_window", (0.42, 0.04, 0.16), (0.0, -0.38, 1.22), make_material("shield_glass", (0.05, 0.08, 0.10), metallic=0.7, roughness=0.12), bevel=0.0)
    receiver = add_box("receiver", (0.28, 0.95, 0.30), (0.0, -0.55, 1.16), dark, bevel=0.02)
    add_box("top_cover", (0.22, 0.62, 0.10), (0.0, -0.48, 1.34), steel, bevel=0.01)
    barrel = add_cylinder("barrel", 0.055, 1.85, (0.0, -1.85, 1.18), chrome, rotation=(math.radians(90), 0, 0), verts=14)
    jacket = add_cylinder("barrel_jacket", 0.085, 0.72, (0.0, -1.28, 1.18), dark, rotation=(math.radians(90), 0, 0), verts=14)
    # Perforations as small dark rings
    for i, y in enumerate((-1.08, -1.22, -1.36, -1.50)):
        add_cylinder(f"vent_{i}", 0.092, 0.04, (0.0, y, 1.18), steel, rotation=(math.radians(90), 0, 0), verts=12)
    muzzle = add_cylinder("flash_hider", 0.07, 0.16, (0.0, -2.82, 1.18), dark, rotation=(math.radians(90), 0, 0), verts=12)
    ammo_box = add_box("ammo_box", (0.26, 0.40, 0.30), (-0.34, -0.52, 1.12), ammo, bevel=0.02)
    add_box("ammo_lid", (0.27, 0.41, 0.04), (-0.34, -0.52, 1.29), ammo, bevel=0.01)
    add_cylinder("charging", 0.025, 0.18, (0.18, -0.22, 1.18), brass, rotation=(0, math.radians(90), 0), verts=8)
    add_sphere("sight", 0.04, (0.0, -0.95, 1.38), dark, segments=10, rings=6)
    muzzle_empty = add_empty("muzzle", (0.0, -2.92, 1.18))

    from lib_mesh import parent_keep
    import bpy
    for obj in list(bpy.context.scene.objects):
        if obj == swivel or obj.type not in {"MESH", "EMPTY"}:
            continue
        if obj.name in {"pintle_base", "pintle"} or obj.name.startswith("tripod_"):
            continue
        parent_keep(obj, swivel)

    export_glb("turret-50cal.glb")
    render_preview("turret-50cal.png", (2.8, 2.6, 1.9), (0.0, -0.8, 1.05), lens=40)


if __name__ == "__main__":
    build()
