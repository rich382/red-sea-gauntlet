# High-detail container feeder for RED SEA GAUNTLET.
# Run: blender --background --python blender/build_cargo_ship.py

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
    paint_hull_vertex_colors,
    export_glb,
    loft_closed,
    make_container,
    make_handrail,
    make_material,
    render_preview,
    reset_scene,
    ship_section,
)


def three_to_blender(x, y, z):
    # Three.js (x, y, z_bow+) -> Blender (x, y=-z, z=y)
    return (x, -z, y)


def build():
    reset_scene()

    antifoul = make_material("hull_antifoul", (0.48, 0.12, 0.10), metallic=0.18, roughness=0.62)
    boot = make_material("hull_boot", (0.90, 0.90, 0.86), metallic=0.08, roughness=0.48)
    topside = make_material("hull_topside", (0.10, 0.16, 0.24), metallic=0.42, roughness=0.46)
    deck = make_material("deck_nonskid", (0.18, 0.21, 0.24), metallic=0.28, roughness=0.78)
    white = make_material("superstructure_white", (0.82, 0.85, 0.88), metallic=0.12, roughness=0.42)
    slate = make_material("slate_trim", (0.18, 0.23, 0.29), metallic=0.38, roughness=0.48)
    dark = make_material("dark_metal", (0.08, 0.09, 0.11), metallic=0.86, roughness=0.32)
    chrome = make_material("chrome", (0.78, 0.82, 0.86), metallic=0.95, roughness=0.18)
    orange = make_material("safety_orange", (0.82, 0.28, 0.08), metallic=0.22, roughness=0.42)
    glass = make_material("bridge_glass", (0.03, 0.08, 0.12), metallic=0.92, roughness=0.06)
    rail = make_material("handrail", (0.72, 0.75, 0.78), metallic=0.88, roughness=0.28)
    funnel_mat = make_material("funnel", (0.16, 0.20, 0.26), metallic=0.48, roughness=0.40)
    container_mats = [
        make_material("ctr_blue", (0.10, 0.28, 0.48), metallic=0.46, roughness=0.52),
        make_material("ctr_green", (0.10, 0.34, 0.24), metallic=0.46, roughness=0.52),
        make_material("ctr_orange", (0.72, 0.32, 0.08), metallic=0.42, roughness=0.50),
        make_material("ctr_red", (0.55, 0.14, 0.12), metallic=0.44, roughness=0.52),
        make_material("ctr_slate", (0.24, 0.29, 0.34), metallic=0.48, roughness=0.50),
    ]

    # Stations in Three.js Z (bow positive). Converted to Blender Y = -Z.
    stations = [
        {"z": -18.8, "half": 5.45, "flare": 5.95, "yb": -1.65, "yt": 4.30, "bow": 0.00, "bulb": 0.00},
        {"z": -16.5, "half": 5.85, "flare": 6.12, "yb": -2.05, "yt": 4.24, "bow": 0.00, "bulb": 0.00},
        {"z": -14.0, "half": 6.00, "flare": 6.20, "yb": -2.25, "yt": 4.20, "bow": 0.00, "bulb": 0.00},
        {"z": -5.0, "half": 6.10, "flare": 6.25, "yb": -2.30, "yt": 4.18, "bow": 0.00, "bulb": 0.00},
        {"z": 6.5, "half": 6.10, "flare": 6.25, "yb": -2.30, "yt": 4.18, "bow": 0.00, "bulb": 0.00},
        {"z": 14.5, "half": 5.35, "flare": 6.00, "yb": -2.25, "yt": 4.45, "bow": 0.12, "bulb": 0.00},
        {"z": 18.0, "half": 4.15, "flare": 5.25, "yb": -2.10, "yt": 4.85, "bow": 0.38, "bulb": 0.15},
        {"z": 21.0, "half": 2.65, "flare": 3.95, "yb": -1.55, "yt": 5.25, "bow": 0.62, "bulb": 0.85},
        {"z": 23.2, "half": 1.35, "flare": 2.45, "yb": -1.15, "yt": 5.62, "bow": 0.82, "bulb": 1.15},
        {"z": 24.6, "half": 0.55, "flare": 1.15, "yb": -0.55, "yt": 5.95, "bow": 0.94, "bulb": 0.55},
        {"z": 25.4, "half": 0.10, "flare": 0.22, "yb": 0.15, "yt": 6.18, "bow": 1.00, "bulb": 0.00},
    ]

    rings = []
    for s in stations:
        loop = ship_section(s["half"], s["yb"], s["yt"], s["flare"], -s["z"], s["bow"], s["bulb"])
        rings.append(loop)

    hull = loft_closed("cargo-hull-continuous", rings, topside, cap=True, smooth=True)
    paint_hull_vertex_colors(
        hull,
        [
            (0.48, 0.12, 0.10),
            (0.90, 0.90, 0.86),
            (0.10, 0.16, 0.24),
            (0.18, 0.21, 0.24),
        ],
    )

    # Recessed cargo well coaming
    add_box("cargo_coaming_p", (0.28, 32.4, 0.72), (-6.08, 1.4, 4.62), white, bevel=0.03)
    add_box("cargo_coaming_s", (0.28, 32.4, 0.72), (6.08, 1.4, 4.62), white, bevel=0.03)
    add_box("cargo_coaming_bow", (12.2, 0.28, 0.72), (0.0, -16.6, 4.78), white, bevel=0.03)
    add_box("forecastle", (8.4, 5.6, 0.22), (0.0, -19.4, 5.05), deck, bevel=0.02)
    add_box("breakwater", (7.4, 0.38, 1.28), (0.0, -16.7, 5.55), slate, rotation=(math.radians(-14), 0, 0), bevel=0.03)
    add_cylinder("windlass", 0.42, 2.3, (0.0, -21.6, 5.55), dark, rotation=(0, math.radians(90), 0), verts=14)

    for side in (-1, 1):
        add_box("anchor", (0.32, 0.78, 1.22), (side * 4.25, -20.2, 3.55), dark, rotation=(0, 0, side * 0.42), bevel=0.02)
        add_cylinder("hawse", 0.22, 0.55, (side * 4.55, -21.4, 4.15), dark, rotation=(math.radians(90), 0, 0), verts=12)

    # Superstructure aft
    add_box("house_t1_trim", (10.7, 8.1, 0.62), (0.0, 13.0, 4.56), slate, bevel=0.03)
    add_box("house_t1", (10.35, 7.75, 2.85), (0.0, 13.0, 6.25), white, bevel=0.04)
    add_box("house_t1_win", (10.48, 5.7, 0.48), (0.0, 12.9, 6.70), glass, bevel=0.01)
    add_box("house_t2_deck", (11.15, 8.15, 0.20), (0.0, 12.9, 7.78), slate, bevel=0.02)
    add_box("house_t2", (9.15, 6.15, 2.78), (0.0, 13.1, 9.25), white, bevel=0.04)
    add_box("house_t2_win", (9.28, 4.55, 0.46), (0.0, 13.05, 9.70), glass, bevel=0.01)

    for side in (-1, 1):
        add_box("stair", (0.58, 3.5, 0.16), (side * 5.05, 11.45, 9.15), dark, rotation=(math.radians(-38), 0, 0), bevel=0.01)
        make_handrail(
            f"stair_rail_{side}",
            [
                (side * 5.28, 12.9, 8.15),
                (side * 5.28, 11.4, 9.35),
                (side * 5.28, 9.9, 10.55),
            ],
            rail,
        )

    add_box("bridge_wing_floor", (14.2, 4.5, 0.24), (0.0, 12.55, 10.82), slate, bevel=0.02)
    add_box("bridge_base", (10.35, 4.15, 1.05), (0.0, 12.65, 11.48), white, bevel=0.03)
    add_box("bridge_glass", (10.15, 4.05, 1.18), (0.0, 12.62, 12.52), glass, bevel=0.01)
    add_box("bridge_roof", (10.85, 4.55, 0.42), (0.0, 12.58, 13.28), white, bevel=0.03)
    for mx in (-4.2, -2.52, -0.84, 0.84, 2.52, 4.2):
        add_box("mullion", (0.12, 4.12, 1.20), (mx, 12.62, 12.52), slate, bevel=0.0)

    for side in (-1, 1):
        add_box("bridge_wing", (1.7, 3.4, 0.18), (side * 6.55, 12.55, 10.95), slate, bevel=0.02)
        make_handrail(
            f"wing_rail_{side}",
            [
                (side * 7.25, 14.1, 11.85),
                (side * 7.25, 12.55, 11.85),
                (side * 7.25, 11.0, 11.85),
            ],
            rail,
        )
        nav_mat = make_material("nav_red", (0.55, 0.08, 0.08), metallic=0.1, roughness=0.25, emission=(1.0, 0.12, 0.12), emission_strength=4.0) if side < 0 else make_material("nav_green", (0.08, 0.55, 0.18), metallic=0.1, roughness=0.25, emission=(0.1, 1.0, 0.25), emission_strength=4.0)
        add_sphere("nav_light", 0.18, three_to_blender(side * 6.95, 11.30, -13.45), nav_mat)

    for side in (-1, 1):
        add_cylinder("satcom_ped", 0.22, 0.58, (side * 3.25, 13.15, 13.72), slate, verts=12)
        add_sphere("satcom", 0.56, (side * 3.25, 13.15, 14.28), white, segments=18, rings=12)

    # Lattice radar mast
    add_cylinder("mast", 0.16, 5.4, (0.0, 12.65, 16.15), white, verts=10)
    add_box("yard", (4.3, 0.12, 0.12), (0.0, 12.65, 17.55), white, bevel=0.01)
    for dx in (-0.28, 0.28):
        add_cylinder("mast_leg", 0.045, 4.6, (dx, 12.65, 15.85), white, verts=8)
    radar = add_empty("radarPivot", (0.0, 12.65, 19.20))
    bar = add_box("radar_bar", (3.7, 0.28, 0.22), (0.0, 12.65, 19.20), white, bevel=0.015)
    hub = add_cylinder("radar_hub", 0.28, 0.38, (0.0, 12.65, 19.20), dark, verts=12)
    from lib_mesh import parent_keep
    parent_keep(bar, radar)
    parent_keep(hub, radar)

    # Funnel
    funnel = add_cone("funnel", 1.55, 1.12, 4.5, (0.0, 16.55, 12.05), funnel_mat, rotation=(math.radians(-10), 0, 0), verts=16)
    funnel.scale = (0.88, 1.28, 1.0)
    add_cylinder("funnel_stripe", 1.38, 1.15, (0.0, 16.62, 12.55), orange, rotation=(math.radians(-10), 0, 0), verts=16)
    add_cylinder("funnel_cowl", 1.22, 0.72, (0.0, 16.78, 14.35), dark, rotation=(math.radians(-10), 0, 0), verts=16)
    for ex in (-0.40, 0.40):
        add_cylinder("exhaust", 0.22, 1.05, (ex, 16.85, 15.05), dark, verts=12)

    # Deck crane
    add_cylinder("crane_ped", 0.78, 5.2, (0.0, 0.45, 6.85), orange, verts=14)
    add_box("crane_cab", (1.55, 2.05, 1.65), (0.0, 0.65, 9.85), orange, bevel=0.04)
    add_box("crane_boom", (0.38, 11.2, 0.42), (0.0, -4.4, 12.15), orange, rotation=(math.radians(-18), 0, 0), bevel=0.02)
    add_cylinder("crane_cable", 0.035, 5.6, (0.0, -9.4, 11.15), dark, verts=8)
    add_box("crane_hook", (0.22, 0.22, 0.38), (0.0, -9.4, 8.25), dark, bevel=0.02)

    # Containers in recessed well
    colors_cycle = 0
    z_rows = [-4.2, 3.3, 10.8]
    x_cols = [-3.22, 0.0, 3.22]
    for rz, z in enumerate(z_rows):
        for cx, x in enumerate(x_cols):
            stack = 1 if rz == 2 else (2 if cx == 1 else 1 + ((rz + cx) % 2))
            for sy in range(stack):
                loc = (x, -z, 5.58 + sy * 2.62)
                make_container(f"container_{rz}_{cx}_{sy}", loc, container_mats, colors_cycle)
                colors_cycle += 1
    for lz in (-0.45, 7.05):
        add_box("lashing", (10.7, 0.48, 0.26), (0.0, -lz, 6.85), slate, bevel=0.02)

    # Lifeboats on davits
    for side in (-1, 1):
        boat = add_sphere("lifeboat", 0.78, (side * 5.85, 12.85, 8.55), orange, segments=16, rings=10, scale=(0.85, 2.15, 0.72))
        add_box("lifeboat_cabin", (0.95, 1.6, 0.55), (side * 5.85, 12.85, 9.05), white, bevel=0.03)
        add_box("davit_a", (0.16, 0.16, 1.55), (side * 5.45, 14.15, 8.55), white, bevel=0.015)
        add_box("davit_b", (0.16, 0.16, 1.55), (side * 5.45, 11.55, 8.55), white, bevel=0.015)
        add_cylinder("davit_arm", 0.07, 1.15, (side * 5.85, 14.15, 9.35), white, rotation=(0, math.radians(90), 0), verts=8)

    # Deck rails along cargo well
    for side in (-1, 1):
        pts = [(side * 6.18, y, 5.55) for y in [15.5, 10.0, 4.0, -2.0, -8.0, -14.0]]
        make_handrail(f"deck_rail_{side}", pts, rail)

    add_empty("turretMount_0", three_to_blender(0.0, 5.75, 20.8))
    add_empty("turretMount_1", three_to_blender(-6.1, 11.2, -12.5))
    add_empty("turretMount_2", three_to_blender(6.1, 11.2, -12.5))
    add_empty("turretMount_3", three_to_blender(0.0, 13.6, -12.2))

    from lib_mesh import join_static_by_material
    join_static_by_material(["cargo-hull-continuous", "radarPivot", "radar_bar", "radar_hub"])

    export_glb("cargo-ship.glb")
    render_preview("cargo-ship.png", (28.0, -34.0, 16.0), (0.0, -2.0, 6.0), lens=32)


if __name__ == "__main__":
    build()
