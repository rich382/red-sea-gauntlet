# High-detail weathered container feeder for RED SEA GAUNTLET.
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
    export_glb,
    loft_closed,
    make_container,
    make_handrail,
    make_material,
    make_pbr_material,
    new_mesh_object,
    parent_keep,
    render_preview,
    reset_scene,
    ship_section,
    unwrap_cube,
    unwrap_hull_by_height,
)


def three_to_blender(x, y, z):
    return (x, -z, y)


def build():
    reset_scene()

    hull_mat = make_pbr_material("hull_weathered", "cargo_hull", metallic=0.16, roughness=0.50)
    deck = make_pbr_material("deck_nonskid", "deck", metallic=0.28, roughness=0.78)
    white = make_pbr_material("superstructure_white", "white_paint", metallic=0.14, roughness=0.40)
    slate = make_pbr_material("slate_trim", "slate", metallic=0.38, roughness=0.48)
    dark = make_pbr_material("dark_metal", "gunmetal", metallic=0.86, roughness=0.32)
    chrome = make_pbr_material("chrome", "chrome", metallic=0.95, roughness=0.18)
    orange = make_pbr_material("safety_orange", "orange", metallic=0.22, roughness=0.42)
    funnel_mat = make_pbr_material("funnel", "funnel", metallic=0.48, roughness=0.44)
    rail = make_pbr_material("handrail", "chrome", metallic=0.88, roughness=0.28)
    glass = make_material(
        "bridge_glass",
        (0.03, 0.08, 0.12),
        metallic=0.92,
        roughness=0.06,
        emission=(0.55, 0.32, 0.12),
        emission_strength=0.55,
        alpha=0.82,
    )
    container_mats = [
        make_pbr_material("ctr_blue", "ctr_blue", metallic=0.46, roughness=0.52),
        make_pbr_material("ctr_green", "ctr_green", metallic=0.46, roughness=0.52),
        make_pbr_material("ctr_orange", "ctr_orange", metallic=0.42, roughness=0.50),
        make_pbr_material("ctr_red", "ctr_red", metallic=0.44, roughness=0.52),
        make_pbr_material("ctr_slate", "ctr_slate", metallic=0.48, roughness=0.50),
    ]

    stations = [
        {"z": -18.8, "half": 5.45, "flare": 5.95, "yb": -1.65, "yt": 4.30, "bow": 0.00, "bulb": 0.00},
        {"z": -16.5, "half": 5.85, "flare": 6.12, "yb": -2.05, "yt": 4.24, "bow": 0.00, "bulb": 0.00},
        {"z": -14.0, "half": 6.00, "flare": 6.20, "yb": -2.25, "yt": 4.20, "bow": 0.00, "bulb": 0.00},
        {"z": -8.0, "half": 6.08, "flare": 6.24, "yb": -2.28, "yt": 4.18, "bow": 0.00, "bulb": 0.00},
        {"z": -5.0, "half": 6.10, "flare": 6.25, "yb": -2.30, "yt": 4.18, "bow": 0.00, "bulb": 0.00},
        {"z": 2.0, "half": 6.10, "flare": 6.25, "yb": -2.30, "yt": 4.18, "bow": 0.00, "bulb": 0.00},
        {"z": 6.5, "half": 6.10, "flare": 6.25, "yb": -2.30, "yt": 4.18, "bow": 0.00, "bulb": 0.00},
        {"z": 11.0, "half": 5.85, "flare": 6.15, "yb": -2.28, "yt": 4.28, "bow": 0.04, "bulb": 0.00},
        {"z": 14.5, "half": 5.35, "flare": 6.00, "yb": -2.25, "yt": 4.45, "bow": 0.12, "bulb": 0.00},
        {"z": 18.0, "half": 4.15, "flare": 5.25, "yb": -2.10, "yt": 4.85, "bow": 0.38, "bulb": 0.22},
        {"z": 20.2, "half": 3.15, "flare": 4.45, "yb": -1.85, "yt": 5.08, "bow": 0.52, "bulb": 0.62},
        {"z": 21.6, "half": 2.35, "flare": 3.55, "yb": -1.72, "yt": 5.32, "bow": 0.68, "bulb": 1.05},
        {"z": 23.2, "half": 1.35, "flare": 2.45, "yb": -1.15, "yt": 5.62, "bow": 0.82, "bulb": 1.22},
        {"z": 24.6, "half": 0.55, "flare": 1.15, "yb": -0.55, "yt": 5.95, "bow": 0.94, "bulb": 0.55},
        {"z": 25.4, "half": 0.10, "flare": 0.22, "yb": 0.15, "yt": 6.18, "bow": 1.00, "bulb": 0.00},
    ]

    rings = [ship_section(s["half"], s["yb"], s["yt"], s["flare"], -s["z"], s["bow"], s["bulb"]) for s in stations]
    hull = loft_closed("cargo-hull-continuous", rings, hull_mat, cap=True, smooth=True)
    unwrap_hull_by_height(hull, u_repeat=1.0)

    # Proud boot-top band that wraps the stern transom as a perfectly horizontal stripe.
    boot_mat = make_pbr_material("boot_top", "white_paint", metallic=0.05, roughness=0.40)
    boot_z0, boot_z1 = 0.92, 1.28
    boot_verts = []
    boot_faces = []
    usable = [s for s in stations if s["half"] >= 1.2]
    for i, s in enumerate(usable):
        half = s["half"] + 0.06
        # Sit the stern wrap just aft of the transom so the hull cannot bury it.
        y = -s["z"] + (0.08 if i == 0 else 0.0)
        boot_verts.append((-half, y, boot_z0))
        boot_verts.append((-half, y, boot_z1))
        boot_verts.append((half, y, boot_z0))
        boot_verts.append((half, y, boot_z1))
    for i in range(len(usable) - 1):
        a = i * 4
        b = (i + 1) * 4
        # port side, starboard side
        boot_faces.append((a, b, b + 1, a + 1))
        boot_faces.append((a + 2, a + 3, b + 3, b + 2))
    # stern transom wrap, perfectly horizontal
    boot_faces.append((0, 1, 3, 2))
    boot = new_mesh_object("boot_top_band", boot_verts, boot_faces, boot_mat, smooth=False)
    unwrap_cube(boot, scale=1.0)

    name_mat = make_pbr_material("ship_nameplate", "ship_name", metallic=0.12, roughness=0.46)
    for side, yaw in ((1, 0.0), (-1, math.pi)):
        plate = add_box(
            "nameplate_s" if side > 0 else "nameplate_p",
            (0.04, 11.6, 1.35),
            (side * 6.22, -1.2, 2.85),
            name_mat,
            bevel=0.0,
        )
        unwrap_cube(plate, scale=1.0)
        # Force a clean 0-1 UV so the painted name stays crisp and upright.
        uv = plate.data.uv_layers.active.data
        xs = [v.co.x for v in plate.data.vertices]
        ys = [v.co.y for v in plate.data.vertices]
        zs = [v.co.z for v in plate.data.vertices]
        ymin, ymax = min(ys), max(ys)
        zmin, zmax = min(zs), max(zs)
        for poly in plate.data.polygons:
            for li in poly.loop_indices:
                co = plate.data.vertices[plate.data.loops[li].vertex_index].co
                u = (co.y - ymin) / max(1e-5, ymax - ymin)
                if side < 0:
                    u = 1.0 - u
                v = (co.z - zmin) / max(1e-5, zmax - zmin)
                uv[li].uv = (u, v)

    add_box("cargo_coaming_p", (0.28, 32.4, 0.72), (-6.08, 1.4, 4.62), white, bevel=0.03)
    add_box("cargo_coaming_s", (0.28, 32.4, 0.72), (6.08, 1.4, 4.62), white, bevel=0.03)
    add_box("cargo_coaming_bow", (12.2, 0.28, 0.72), (0.0, -16.6, 4.78), white, bevel=0.03)
    add_box("forecastle", (8.4, 5.6, 0.22), (0.0, -19.4, 5.05), deck, bevel=0.02)
    add_box("main_deck", (11.4, 28.0, 0.12), (0.0, 0.4, 4.28), deck, bevel=0.01)
    add_box("breakwater", (7.4, 0.38, 1.28), (0.0, -16.7, 5.55), slate, rotation=(math.radians(-14), 0, 0), bevel=0.03)
    add_cylinder("windlass", 0.42, 2.3, (0.0, -21.6, 5.55), dark, rotation=(0, math.radians(90), 0), verts=14)
    add_cylinder("windlass_drum_p", 0.28, 0.55, (-0.85, -21.6, 5.55), chrome, rotation=(0, math.radians(90), 0), verts=12)
    add_cylinder("windlass_drum_s", 0.28, 0.55, (0.85, -21.6, 5.55), chrome, rotation=(0, math.radians(90), 0), verts=12)

    for side in (-1, 1):
        add_box("anchor", (0.28, 0.18, 1.35), (side * 4.25, -20.35, 3.45), dark, rotation=(0, 0, side * 0.18), bevel=0.02)
        add_box("anchor_fluke", (0.72, 0.12, 0.42), (side * 4.25, -20.35, 2.85), dark, bevel=0.015)
        add_cylinder("hawse", 0.24, 0.62, (side * 4.55, -21.45, 4.15), dark, rotation=(math.radians(90), 0, 0), verts=12)
        add_cylinder("hawse_lip", 0.30, 0.10, (side * 4.62, -21.72, 4.15), chrome, rotation=(math.radians(90), 0, 0), verts=12)
        add_box("scupper", (0.18, 0.42, 0.12), (side * 6.18, -8.0, 4.22), dark, bevel=0.01)
        add_box("scupper_b", (0.18, 0.42, 0.12), (side * 6.18, 4.0, 4.22), dark, bevel=0.01)

    # Superstructure aft with doors, vents, recessed windows
    add_box("house_t1_trim", (10.7, 8.1, 0.62), (0.0, 13.0, 4.56), slate, bevel=0.06)
    add_box("house_t1", (10.35, 7.75, 2.85), (0.0, 13.0, 6.25), white, bevel=0.10)
    add_box("house_t1_win", (10.48, 5.7, 0.48), (0.0, 12.9, 6.70), glass, bevel=0.01)
    for side in (-1, 1):
        for wy in (11.2, 13.0, 14.8):
            add_box("house_t1_sidewin", (0.08, 0.72, 0.48), (side * 5.20, wy, 6.70), glass, bevel=0.006)
            add_box("house_t1_sidemull", (0.10, 0.08, 0.56), (side * 5.18, wy + 0.42, 6.70), slate, bevel=0.0)
    for wx in (-3.6, -1.8, 0.0, 1.8, 3.6):
        add_box("house_t1_pane", (1.15, 0.08, 0.62), (wx, 9.05, 6.72), glass, bevel=0.008)
        add_box("house_t1_mull", (0.08, 0.10, 0.70), (wx + 0.68, 9.02, 6.72), slate, bevel=0.0)
    add_box("door_t1", (0.08, 0.85, 1.85), (5.20, 11.4, 5.85), slate, bevel=0.015)
    add_box("vent_t1", (0.10, 1.4, 0.55), (-5.22, 14.4, 6.55), dark, bevel=0.01)
    add_box("house_t2_deck", (11.15, 8.15, 0.20), (0.0, 12.9, 7.78), slate, bevel=0.02)
    add_box("house_t2", (9.15, 6.15, 2.78), (0.0, 13.1, 9.25), white, bevel=0.10)
    for side in (-1, 1):
        for wy in (11.6, 13.2, 14.7):
            add_box("house_t2_sidewin", (0.08, 0.68, 0.46), (side * 4.60, wy, 9.70), glass, bevel=0.006)
    add_box("house_t2_win", (9.28, 4.55, 0.46), (0.0, 13.05, 9.70), glass, bevel=0.01)
    for wx in (-2.8, -0.95, 0.95, 2.8):
        add_box("house_t2_pane", (1.05, 0.08, 0.58), (wx, 9.95, 9.72), glass, bevel=0.008)
    add_box("door_t2", (0.08, 0.78, 1.75), (4.60, 11.6, 8.85), slate, bevel=0.015)
    add_box("vent_t2", (0.10, 1.2, 0.48), (-4.62, 14.6, 9.45), dark, bevel=0.01)

    for side in (-1, 1):
        add_box("stair", (0.58, 3.5, 0.16), (side * 5.05, 11.45, 9.15), dark, rotation=(math.radians(-38), 0, 0), bevel=0.01)
        for step in range(6):
            add_box(
                f"tread_{side}_{step}",
                (0.52, 0.28, 0.05),
                (side * 5.05, 12.55 - step * 0.42, 8.35 + step * 0.32),
                dark,
                bevel=0.005,
            )
        make_handrail(
            f"stair_rail_{side}",
            [
                (side * 5.28, 12.9, 8.15),
                (side * 5.28, 11.4, 9.35),
                (side * 5.28, 9.9, 10.55),
            ],
            rail,
        )

    add_box("bridge_wing_floor", (14.2, 4.5, 0.24), (0.0, 12.55, 10.82), slate, bevel=0.04)
    add_box("bridge_base", (10.35, 4.15, 1.05), (0.0, 12.65, 11.48), white, bevel=0.08)
    add_box("bridge_glass", (10.15, 4.05, 1.18), (0.0, 12.62, 12.52), glass, bevel=0.01)
    add_box("bridge_visor", (10.55, 0.42, 0.28), (0.0, 10.48, 13.18), white, rotation=(math.radians(-18), 0, 0), bevel=0.02)
    add_box("bridge_roof", (10.85, 4.55, 0.42), (0.0, 12.58, 13.28), white, bevel=0.08)
    add_box("bridge_roof_lip", (11.05, 4.75, 0.10), (0.0, 12.58, 13.52), slate, bevel=0.02)
    add_box("bridge_console", (6.4, 0.55, 0.22), (0.0, 11.55, 12.05), make_material("console_glow", (0.18, 0.10, 0.04), emission=(1.0, 0.62, 0.22), emission_strength=1.8), bevel=0.01)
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
        nav_mat = (
            make_material("nav_red", (0.55, 0.08, 0.08), metallic=0.1, roughness=0.25, emission=(1.0, 0.12, 0.12), emission_strength=4.0)
            if side < 0
            else make_material("nav_green", (0.08, 0.55, 0.18), metallic=0.1, roughness=0.25, emission=(0.1, 1.0, 0.25), emission_strength=4.0)
        )
        add_sphere("nav_light", 0.18, three_to_blender(side * 6.95, 11.30, -13.45), nav_mat)

    for side in (-1, 1):
        add_cylinder("satcom_ped", 0.22, 0.58, (side * 3.25, 13.15, 13.72), slate, verts=12)
        add_sphere("satcom", 0.56, (side * 3.25, 13.15, 14.28), white, segments=18, rings=12)

    # Lattice radar mast
    add_cylinder("mast", 0.12, 5.4, (0.0, 12.65, 16.15), white, verts=10)
    add_box("yard", (4.3, 0.12, 0.12), (0.0, 12.65, 17.55), white, bevel=0.01)
    for dx in (-0.32, 0.32):
        add_cylinder("mast_leg", 0.04, 4.8, (dx, 12.65, 15.85), white, verts=8)
        add_cylinder("mast_leg_b", 0.04, 4.8, (dx, 12.95, 15.85), white, verts=8)
    for z in (14.4, 15.6, 16.8, 18.0):
        add_box("mast_rung", (0.72, 0.06, 0.06), (0.0, 12.80, z), white, bevel=0.0)
        add_box("mast_diag", (0.08, 0.42, 0.08), (0.0, 12.80, z + 0.4), white, rotation=(math.radians(35), 0, 0), bevel=0.0)
    add_sphere("mast_light", 0.12, (0.0, 12.65, 19.55), make_material("mast_lamp", (0.9, 0.85, 0.6), emission=(1.0, 0.92, 0.7), emission_strength=3.5))
    radar = add_empty("radarPivot", (0.0, 12.65, 19.20))
    bar = add_box("radar_bar", (3.7, 0.28, 0.22), (0.0, 12.65, 19.20), white, bevel=0.015)
    hub = add_cylinder("radar_hub", 0.28, 0.38, (0.0, 12.65, 19.20), dark, verts=12)
    parent_keep(bar, radar)
    parent_keep(hub, radar)

    funnel = add_cone("funnel", 1.62, 1.02, 4.7, (0.0, 16.55, 12.05), funnel_mat, rotation=(math.radians(-12), 0, 0), verts=22)
    funnel.scale = (0.82, 1.34, 1.0)
    add_cylinder("funnel_stripe", 1.34, 1.05, (0.0, 16.62, 12.55), orange, rotation=(math.radians(-12), 0, 0), verts=18)
    add_cylinder("funnel_soot", 1.18, 0.55, (0.0, 16.74, 13.85), dark, rotation=(math.radians(-12), 0, 0), verts=18)
    add_cylinder("funnel_cowl", 1.18, 0.78, (0.0, 16.82, 14.42), dark, rotation=(math.radians(-12), 0, 0), verts=18)
    for ex in (-0.40, 0.40):
        add_cylinder("exhaust", 0.22, 1.05, (ex, 16.85, 15.05), dark, verts=12)
        add_cylinder("exhaust_lip", 0.26, 0.08, (ex, 16.85, 15.58), chrome, verts=12)

    # Truss cargo crane
    add_cylinder("crane_ped", 0.78, 5.2, (0.0, 0.45, 6.85), orange, verts=14)
    add_box("crane_cab", (1.55, 2.05, 1.65), (0.0, 0.65, 9.85), orange, bevel=0.04)
    add_box("crane_cab_glass", (1.35, 0.08, 0.72), (0.0, -0.38, 10.05), glass, bevel=0.01)
    add_box("crane_boom", (0.22, 11.2, 0.22), (0.0, -4.4, 12.15), orange, rotation=(math.radians(-18), 0, 0), bevel=0.015)
    add_box("crane_boom_b", (0.22, 11.2, 0.22), (0.0, -4.4, 11.55), orange, rotation=(math.radians(-18), 0, 0), bevel=0.015)
    for i, t in enumerate((0.15, 0.35, 0.55, 0.75, 0.92)):
        add_box(
            f"crane_truss_{i}",
            (0.08, 0.08, 0.72),
            (0.0, -0.6 - t * 8.4, 11.55 + t * 1.35),
            orange,
            rotation=(math.radians(-18), 0, math.radians(28 if i % 2 == 0 else -28)),
            bevel=0.0,
        )
    add_cylinder("crane_winch", 0.28, 0.55, (0.0, -1.4, 11.55), dark, rotation=(0, math.radians(90), 0), verts=12)
    add_cylinder("crane_cable", 0.035, 5.6, (0.0, -9.4, 11.15), dark, verts=8)
    add_box("crane_hook", (0.22, 0.22, 0.38), (0.0, -9.4, 8.25), dark, bevel=0.02)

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
        for px in (-4.6, -2.3, 0.0, 2.3, 4.6):
            add_cylinder("lash_post", 0.05, 1.4, (px, -lz, 7.55), dark, verts=8)

    for side in (-1, 1):
        boat = add_sphere("lifeboat", 0.78, (side * 5.85, 12.85, 8.55), orange, segments=18, rings=12, scale=(0.85, 2.15, 0.72))
        unwrap_cube(boat, 0.4)
        add_box("lifeboat_cabin", (0.95, 1.6, 0.55), (side * 5.85, 12.85, 9.05), white, bevel=0.03)
        add_box("lifeboat_window", (0.72, 1.15, 0.22), (side * 5.85, 12.85, 9.22), glass, bevel=0.01)
        add_box("davit_a", (0.16, 0.16, 1.55), (side * 5.45, 14.15, 8.55), white, bevel=0.015)
        add_box("davit_b", (0.16, 0.16, 1.55), (side * 5.45, 11.55, 8.55), white, bevel=0.015)
        add_cylinder("davit_arm", 0.07, 1.15, (side * 5.85, 14.15, 9.35), white, rotation=(0, math.radians(90), 0), verts=8)
        add_cylinder("davit_arm_b", 0.07, 1.15, (side * 5.85, 11.55, 9.35), white, rotation=(0, math.radians(90), 0), verts=8)

    for side in (-1, 1):
        pts = [(side * 6.18, y, 5.55) for y in [15.5, 10.0, 4.0, -2.0, -8.0, -14.0]]
        make_handrail(f"deck_rail_{side}", pts, rail)

    add_empty("turretMount_0", three_to_blender(0.0, 5.75, 20.8))
    add_empty("turretMount_1", three_to_blender(-6.1, 11.2, -12.5))
    add_empty("turretMount_2", three_to_blender(6.1, 11.2, -12.5))
    add_empty("turretMount_3", three_to_blender(0.0, 13.6, -12.2))

    from lib_mesh import join_static_by_material
    join_static_by_material(["cargo-hull-continuous", "radarPivot", "radar_bar", "radar_hub", "nameplate_s", "nameplate_p"])

    export_glb("cargo-ship.glb")
    render_preview("cargo-ship.png", (28.0, -34.0, 16.0), (0.0, -2.0, 6.0), lens=32)


if __name__ == "__main__":
    build()
