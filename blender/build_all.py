# Build every RED SEA GAUNTLET GLB with Blender 5.2.
# "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --python blender/build_all.py

import os
import runpy
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HERE)

SCRIPTS = [
    "build_cargo_ship.py",
    "build_pirate_skiff.py",
    "build_turret_50cal.py",
    "build_water_cannon.py",
    "build_port_crane.py",
]

for script in SCRIPTS:
    print("=" * 60)
    print("Building", script)
    runpy.run_path(os.path.join(HERE, script), run_name="__main__")
