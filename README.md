# RED SEA GAUNTLET

A 3D WebGL (Three.js) Gulf of Aden maritime combat & career game. Command an armed merchant freighter through Pirate Alley—or lead fast Somali pirate skiffs for ransom.

## Features
- **Custom GLSL Gerstner Wave Ocean Shader** with 5 multi-directional waves, analytical normals, Fresnel sky reflection, sunlit subsurface scattering glow, specular sparkle path, whitecap foam, and matching CPU buoyancy so vessels pitch, roll, and heave on the real waves.
- **Dynamic Atmospheric Sky & 4 Weather/Lighting Presets**: Blazing Noon, Golden Sunset, Stormy Squall, and Moonlit Night Raid with sweeping bridge searchlights.
- **Blender 5.2 Weathered PBR Vessels**: Lofted cargo feeder, Somali panga skiff, M2 .50 cal turret, marine water cannon, and port gantry crane exported as `.glb` models with embedded albedo, normal, roughness/metallic, and AO maps. Procedural meshes remain as a load-time fallback.
- **Procedural PBR Canvas Textures**: Corrugated weathered shipping containers, riveted steel hull plating, nonskid deck steel, wooden skiff planking for the fallback path.
- **Visible 3D Vessel Upgrades**: Barbed/razor wire coils along gunwales, swiveling .50 cal deck turrets, high-pressure water monitors, LRAD acoustic dish, reinforced hull armor plates, flare pods, and armed security contractors.
- **Two Full Career Modes**:
  - **Merchant Captain**: Start with $15,000, buy 8 upgrades + hull repair, survive 4 escalating routes to reach the 3D Destination Port.
  - **Pirate Commander**: Start with $8,000, buy 6 upgrades + skiff repair (including RPG-7s, grappling ladders, and AI wingman skiffs), and board/capture 4 escalating target vessels for ransom.
- **Save / Load System**: Auto-save + 3 manual save slots in `localStorage`, plus `.json` Export & Import.
- **Procedural Web Audio Engine**: Ocean surf/wind bed, diesel/outboard hum, .50 cal gunfire, RPG launch & explosions, water cannon spray, boarding klaxon, and fanfare.

## Controls
- **W / S** (or Up / Down): Throttle
- **A / D** (or Left / Right): Rudder / Steer
- **Mouse**: Aim turrets / bow HMG
- **Left Click / Space**: Fire primary weapons
- **Q / Right Click**: High-Pressure Water Cannons (Captain) or RPG-7 Launcher (Pirate)
- **F**: Flare / Chaff Countermeasures (Captain)
- **M**: Toggle Audio Mute
- **Esc**: Pause

## Architecture & Unreal Engine 5 (Colossus) Porting Roadmap
All game balance and progression tables are isolated in pure data modules under `src/data/` for direct export to UE5 DataTables (`UDataTable` / JSON):
- `src/data/upgrades.js` → `DT_CaptainUpgrades` & `DT_PirateUpgrades` (maps `visualMount` directly to StaticMesh socket attachments on the Ship/Skiff Pawn Blueprints)
- `src/data/contracts.js` → `DT_VoyageContracts` & `DT_PirateContracts` (weather presets map to Ultra Dynamic Sky / Volumetric Cloud presets)
- `src/data/vessels.js` → Lighting/Ocean material parameter collections and rank progression tables
- `src/state/career.js` → `USaveGame` struct with identical JSON schema for cross-compatibility
- `src/game/ocean.js` → Direct reference for UE5 Water Plugin / Custom HLSL Gerstner Wave Material + Buoyancy Component

## Development & Build
```bash
npm install
npm run dev      # Local Vite dev server
npm run build    # Builds dist/ + Cloudflare Worker bundle dist/worker.js
npm test         # Runs automated career, save/load, and Worker verification
```

Rebuild the Blender assets with:

```bash
"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --python blender/build_all.py
```
