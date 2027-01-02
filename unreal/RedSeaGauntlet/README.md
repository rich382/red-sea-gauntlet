# Red Sea Gauntlet — Unreal Engine 5.8

Native Windows vertical slice of **Red Sea Gauntlet**, built on Colossus with Unreal Engine **5.8.3**, Visual Studio 2022 C++ tools, and Blender 5.2. The original WebGL game at the repository root is unchanged.

This project is C++ so it can compile on UE 5.8 today and later move toward Unreal Engine 5.9's experimental WebGPU / Wasm browser target.

## Does Unreal run on the web?

Yes, in two different ways:

1. **Pixel Streaming (available in UE 5.8)** — the game runs on this PC (RTX 5090) and streams video + input to a browser over WebRTC. This is the supported browser path for 5.8.
2. **UE 5.9 experimental WebGPU / Wasm export** — a true in-browser Unreal build. Colossus already has a 5.9 install at `C:\Users\rich\Epic Games\UE_5.9`. That path is documented below; this slice ships on 5.8.

## Requirements (Colossus)

| Tool | Path |
| --- | --- |
| Unreal Engine 5.8 | `C:\Program Files\Epic Games\UE_5.8` |
| Visual Studio 2022 + MSVC 14.44 | Community and Build Tools |
| Windows SDK | 10.0.26100 |
| Blender 5.2 | `C:\Program Files\Blender Foundation\Blender 5.2\blender.exe` |
| GPU | NVIDIA GeForce RTX 5090 |

Installed 5.8 plugins used here: Water, Niagara, Pixel Streaming, Pixel Streaming 2, Modeling Tools Editor Mode, Python Editor Script Plugin, Editor Scripting Utilities, Procedural Mesh Component.

## Build

```powershell
cd unreal\RedSeaGauntlet
.\Scripts\BuildEditor.ps1
```

Or:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" `
  RedSeaGauntletEditor Win64 Development `
  -Project="$PWD\RedSeaGauntlet.uproject" -WaitMutex
```

## Hero assets

Blender writes 2K PBR sets (BaseColor, Normal, ORM) plus FBX/GLB meshes into `SourceArt/`:

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --python Tools\blender\build_ue_assets.py
```

Import into Content with Unreal Python:

```powershell
.\Scripts\ImportAssets.ps1
```

## Play on Windows (native, RTX 5090)

```powershell
.\Scripts\RunNative.ps1
```

Or open `RedSeaGauntlet.uproject` in the UE 5.8 editor and press Play.

### Controls

- **1** Captain career · **2** Pirate career · **Enter** confirm / sail
- **W/S** throttle · **A/D** steer · **Mouse** aim
- **LMB / Space** .50 cal or bow HMG
- **Q / RMB** water cannon (Captain) or RPG (Pirate)
- **F** flares (Captain)
- **B** buy highlighted upgrade · **R** repair hull · **Up/Down** armory
- **F5** save slot 1 · **F9** load slot 1 · **Esc** pause

Captain mode: defend the cargo ship to port through distance-paced skiff waves. Pirate mode: capture the merchant and sail it to an anchorage for ransom (see below).

## Boarding and deck combat

From the second wave of each Captain voyage, one tough boarding skiff (yellow marker) tries to latch onto the hull. Sink it, or knock it loose with the water cannon or flares. If the boarding threat reaches 100%, the fight moves to the deck in first person, once per voyage. Clear every boarder and keep your four crew alive. Each crew member saved adds a bonus when the voyage ends. Losing on deck means the pirates capture your ship (see below).

Security Team upgrades put guards beside you, razor wire cuts the number of boarders, and the Captain's Combat Kit improves your armor and weapons. Press **G** in the armory for a practice drill.

- **WASD** move · **Shift** sprint · **Ctrl / C** crouch · **Space** jump
- **LMB** fire · **RMB** aim · **R** reload · **1 / 2 / 3**, **Q** or wheel switch weapon
- Hold **E** to revive downed crew · **[ / ]** mouse sensitivity · **P** pause (**Backspace** while paused to give up)

Rebuild only the deck assets and run the automated deck test with `.\Scripts\DeployGfx.ps1 -Deck`. Results are in `Saved/GfxBuild/deck.log`.

## Captured ships and the comeback

When pirates capture your freighter, choose what happens next. A sunk hull is still an ordinary failed mission.

- **[1] Pay the ransom.** Costs 80% of the contract's base pay plus 10% of what you spent on upgrades, and 25% more for each ransom paid before (up to double). You keep everything.
- **[2] Hire an elite crew.** Locked until the playable raid is added.
- **[3] Abandon the ship** (press twice). You sail three low-paying jobs in a borrowed work boat: a timed courier dash, a freighter escort and a raider hunt. Then you get a new ship with half your purchased upgrade levels, rounded up, one contract tier lower.

Run the automated test for this flow with `.\Scripts\DeployGfx.ps1 -Career`. Results are in `Saved/GfxBuild/career.log`.

## Pirate prize runs

Gunfire pins down a merchant's defenders, which slows their fire and speeds up capture, but it also damages the hull. Sinking the target pays nothing. Once the capture meter is full you take the helm and steer for the marked anchorage before the navy arrives. Patrol boats chase you, and in the last wave a recovery team tries to retake the ship. Knock them off with **Q** or **F**.

The ransom is 50% to 100% of the contract value, depending on the ship's condition. Your skiff and wingmen escort you, and every pirate upgrade also helps on the run home.

Run the automated test for this flow with `.\Scripts\DeployGfx.ps1 -Prize`. Results are in `Saved/GfxBuild/prize.log`.

Saves live in Unreal save slots (`RSG_Auto`, `RSG_Slot1`).

## Play in a browser via Pixel Streaming

UE 5.8 does not export this project as a static WebGL page. Pixel Streaming runs the native game and sends frames to the browser.

1. Build the editor target.
2. Fetch Epic's Pixel Streaming infrastructure (once):

```powershell
cd unreal\RedSeaGauntlet\Saved\PixelStreamingInfrastructure
& "C:\Program Files\Epic Games\UE_5.8\Engine\Plugins\Media\PixelStreaming2\Resources\WebServers\get_ps_servers.bat" /v 5.8
```

3. Start the signalling server from the downloaded infrastructure (`SignallingWebServer`), default streamer port **8888**.
4. Launch the game as a streamer:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" `
  "$PWD\RedSeaGauntlet.uproject" -game -windowed -ResX=1920 -ResY=1080 `
  -PixelStreamingURL=ws://127.0.0.1:8888 -AllowPixelStreamingCommands
```

5. Open the signalling player page in Chrome or Edge (typically `http://127.0.0.1:80`).

`Scripts\RunPixelStreaming.ps1` automates the download + launch steps when the infrastructure scripts are present.

Pixel Streaming 2 is enabled in `RedSeaGauntlet.uproject`. The older Pixel Streaming plugin is also enabled for compatibility.

## UE 5.9 WebGPU notes

Unreal Engine 5.9 on this machine (`C:\Users\rich\Epic Games\UE_5.9`) includes Epic's experimental web export (Wasm + WebGPU), the same family of target used by the horse-stable browser build. To try it later:

1. Copy or retarget this C++ project to 5.9.
2. Install the 5.9 web platform and Emscripten.
3. Package for Wasm, then serve the output over HTTP(S).

Lumen, hardware ray tracing, and the Water plugin will need a forward/WebGPU-friendly fallback on that target. Keep this 5.8 project as the high-end native + Pixel Streaming build.

## Screenshots

```powershell
.\Scripts\CaptureScreenshots.ps1
```

The `-RSGShot` run writes:

- `Screenshots/01-captain-bridge-deck.png`
- `Screenshots/02-pirate-skiff-attack.png`
- `Screenshots/03-hero-cargo-ocean.png`

## Project layout

- `Source/RedSeaGauntlet` — C++ game mode, vessels, Gerstner ocean, HUD, save game
- Visible ocean is the multi-Gerstner procedural surface. Water plugin `WaterZone` / `WaterBodyOcean` actors are spawned for setup, then hidden at runtime because the default ocean body rendered as a bounded volume on this map.
- `Tools/blender` — Blender 5.2 hero asset build
- `Tools/unreal` — editor Python import / map setup
- `Content` — imported meshes, textures, materials, `L_RedSea` map
- `Config` — Lumen, DX12 SM6, Pixel Streaming-ready defaults
