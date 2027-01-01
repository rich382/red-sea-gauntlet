# Articulated marine fire-monitor water cannon.
# Run: blender --background --python blender/build_water_cannon.py

import math
import os
import sys

sys.path.append(os.path.dirname(__file__))
from lib_mesh import (  # noqa: E402
    add_box,
    add_cone,
    add_cylinder,
    add_empty,
    add_sphere,
    add_torus,
    export_glb,
    make_material,
    render_preview,
    reset_scene,
)


def build():
    reset_scene()
    red = make_material("monitor_red", (0.78, 0.10, 0.10), metallic=0.62, roughness=0.30)
    chrome = make_material("monitor_chrome", (0.80, 0.84, 0.88), metallic=0.95, roughness=0.16)
    dark = make_material("monitor_dark", (0.12, 0.13, 0.15), metallic=0.8, roughness=0.34)
    brass = make_material("monitor_brass", (0.62, 0.46, 0.16), metallic=0.88, roughness=0.28)

    add_cylinder("base_flange", 0.34, 0.10, (0.0, 0.0, 0.05), dark, verts=16)
    add_cylinder("stand", 0.20, 0.82, (0.0, 0.0, 0.48), red, verts=16)
    add_torus("swivel_ring", 0.22, 0.045, (0.0, 0.0, 0.92), chrome, major_seg=16, minor_seg=8)
    add_sphere("elbow", 0.24, (0.0, 0.0, 1.05), red, segments=14, rings=10)
    barrel = add_cylinder("barrel", 0.13, 0.95, (0.0, -0.42, 1.18), red, rotation=(math.radians(68), 0, 0), verts=16)
    add_cone("nozzle", 0.16, 0.08, 0.42, (0.0, -0.92, 1.38), chrome, rotation=(math.radians(68), 0, 0), verts=16)
    add_cylinder("tip", 0.07, 0.12, (0.0, -1.12, 1.46), chrome, rotation=(math.radians(68), 0, 0), verts=12)
    add_cylinder("wheel_stem", 0.03, 0.28, (0.28, 0.0, 1.05), brass, rotation=(0, math.radians(90), 0), verts=8)
    add_torus("handwheel", 0.16, 0.022, (0.44, 0.0, 1.05), brass, rotation=(0, math.radians(90), 0), major_seg=14, minor_seg=6)
    add_box("valve", (0.12, 0.18, 0.16), (0.0, 0.22, 0.72), dark, bevel=0.015)
    add_empty("nozzleTip", (0.0, -1.18, 1.50))

    export_glb("water-cannon.glb")
    render_preview("water-cannon.png", (2.2, -2.6, 1.8), (0.0, -0.3, 0.9), lens=40)


if __name__ == "__main__":
    build()
