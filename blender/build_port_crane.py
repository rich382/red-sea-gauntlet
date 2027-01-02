# Steel-truss port gantry crane.
# Run: blender --background --python blender/build_port_crane.py

import math
import os
import sys

sys.path.append(os.path.dirname(__file__))
from lib_mesh import (  # noqa: E402
    add_box,
    add_cylinder,
    export_glb,
    make_handrail,
    make_material,
    make_pbr_material,
    render_preview,
    reset_scene,
)


def truss_beam(name, start, end, material, thickness=0.18):
    sx, sy, sz = start
    ex, ey, ez = end
    mx, my, mz = (sx + ex) * 0.5, (sy + ey) * 0.5, (sz + ez) * 0.5
    dx, dy, dz = ex - sx, ey - sy, ez - sz
    length = math.sqrt(dx * dx + dy * dy + dz * dz)
    obj = add_box(name, (thickness, length, thickness), (mx, my, mz), material, bevel=0.01)
    direction = __import__("mathutils").Vector((dx, dy, dz))
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = direction.to_track_quat("Y", "Z")
    return obj


def build():
    reset_scene()
    red = make_pbr_material("crane_red", "crane_red", metallic=0.55, roughness=0.40)
    white = make_pbr_material("crane_white", "white_paint", metallic=0.28, roughness=0.42)
    dark = make_pbr_material("crane_dark", "gunmetal", metallic=0.78, roughness=0.36)
    yellow = make_pbr_material("crane_yellow", "orange", metallic=0.35, roughness=0.45)
    glass = make_material("crane_glass", (0.05, 0.10, 0.14), metallic=0.85, roughness=0.08)

    # Four lattice legs
    for lx in (-7.5, 7.5):
        for ly in (-4.5, 4.5):
            add_box("leg", (1.15, 1.15, 34.0), (lx, ly, 17.0), red, bevel=0.04)
            for z in (6.0, 14.0, 22.0, 30.0):
                add_box("leg_band", (1.35, 1.35, 0.28), (lx, ly, z), white, bevel=0.02)
        truss_beam("brace_a", (lx, -4.5, 4.0), (lx, 4.5, 16.0), red, 0.22)
        truss_beam("brace_b", (lx, 4.5, 4.0), (lx, -4.5, 16.0), red, 0.22)
        truss_beam("brace_c", (lx, -4.5, 16.0), (lx, 4.5, 28.0), red, 0.22)
        truss_beam("brace_d", (lx, 4.5, 16.0), (lx, -4.5, 28.0), red, 0.22)

    for ly in (-4.5, 4.5):
        truss_beam("cross_a", (-7.5, ly, 8.0), (7.5, ly, 20.0), red, 0.22)
        truss_beam("cross_b", (7.5, ly, 8.0), (-7.5, ly, 20.0), red, 0.22)

    add_box("sill_p", (17.6, 1.4, 1.6), (0.0, -4.5, 33.4), red, bevel=0.04)
    add_box("sill_s", (17.6, 1.4, 1.6), (0.0, 4.5, 33.4), red, bevel=0.04)
    add_box("portal", (2.2, 11.0, 2.0), (0.0, 0.0, 34.2), red, bevel=0.04)

    # Boom / girder reaching toward the water (-Y)
    add_box("boom", (2.6, 52.0, 2.2), (0.0, -18.0, 36.4), white, bevel=0.05)
    add_box("boom_rail", (0.28, 50.0, 0.22), (-1.15, -18.0, 37.6), dark, bevel=0.01)
    add_box("boom_rail_b", (0.28, 50.0, 0.22), (1.15, -18.0, 37.6), dark, bevel=0.01)
    for i, y in enumerate(range(-40, 8, 6)):
        add_box(f"boom_truss_{i}", (2.4, 0.18, 1.6), (0.0, float(y), 36.4), white, bevel=0.01)

    add_box("trolley", (3.8, 3.6, 1.8), (0.0, -24.0, 34.6), dark, bevel=0.04)
    add_cylinder("hoist", 0.08, 10.0, (0.0, -24.0, 28.6), dark, verts=8)
    add_box("spreader", (6.2, 2.2, 0.45), (0.0, -24.0, 23.4), yellow, bevel=0.03)

    add_box("cab", (2.6, 2.8, 2.4), (4.6, -2.2, 32.4), white, bevel=0.04)
    add_box("cab_glass", (2.4, 0.12, 1.3), (4.6, -3.55, 32.6), glass, bevel=0.01)
    make_handrail("cab_rail", [(3.4, -3.6, 33.6), (4.6, -3.6, 33.6), (5.8, -3.6, 33.6)], white)

    add_box("machinery", (6.4, 4.2, 2.6), (-3.2, 1.4, 35.6), red, bevel=0.05)
    add_cylinder("cable_drum", 0.85, 2.2, (-3.2, 1.4, 37.4), dark, rotation=(0, math.radians(90), 0), verts=14)

    export_glb("port-crane.glb")
    render_preview("port-crane.png", (28.0, -42.0, 22.0), (0.0, -10.0, 22.0), lens=32)


if __name__ == "__main__":
    build()
