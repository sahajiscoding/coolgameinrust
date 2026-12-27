# NEON VELOCITY

A GTA-style open-world game built in **Unreal Engine 5.4** (C++) with a polished
**Electron launcher** that auto-updates both itself and the game.

Cruise a procedurally generated neon city at sunset or midnight, run cash
deliveries, race the clock, carjack traffic, and try to keep the police off your
tail. Everything — buildings, traffic AI, peds, missions, wanted system,
day/night cycle — is generated and simulated in C++ at runtime.

![Windows](https://img.shields.io/badge/Windows-supported-blue) ![macOS](https://img.shields.io/badge/macOS-supported-blue) ![Linux](https://img.shields.io/badge/Linux-supported-blue) ![UE 5.4](https://img.shields.io/badge/UnrealEngine-5.4-orange) ![Electron](https://img.shields.io/badge/Launcher-Electron%2031-blueviolet)

## Quick start (players)

1. Download the launcher for your OS from the
   [latest release](https://github.com/sahajiscoding/coolgameinrust/releases).
2. Run it. Click **DOWNLOAD GAME** — the launcher fetches the Unreal build,
   verifies its SHA-256 checksum, and installs it next to the launcher.
3. Click **PLAY**. Future updates download automatically from the
   **Updates** tab.

## Building from source

### Prerequisites

- **Unreal Engine 5.4** (free from the Epic Games Launcher) with C++ support
  (Visual Studio 2022 on Windows / Xcode on macOS / clang on Linux)
- **Node.js 20+** for the launcher

### 1. Generate the project assets & map (one time)

The C++ code builds the whole city at runtime, but the textures, sounds,
materials and the default map need one editor-side generation step:

```bat
:: Windows (set UE_ROOT if UE is not in the default location)
Scripts\GenerateProject.bat
```

```bash
# macOS / Linux
bash Scripts/GenerateProject.sh
```

This imports `Content/SourceTextures` + `Content/SourceAudio`, builds the
materials (`M_Solid`, `M_Road`, facades A–D, …), creates `/Game/Maps/NeonCity`
with the city director, sun, sky, fog and post-process volume, and points the
engine config at that map. Re-run any time after changing source textures:

```bash
python3 Scripts/generate_assets.py   # regenerate PNG/WAV sources procedurally
```

### 2. Open and play in the editor

Open `NeonVelocity.uproject`, let it build the `NeonVelocity` module, then
press **Play** (make sure `/Game/Maps/NeonCity` is the open map). You'll start
in the main menu with a slow orbiting attract camera over the city.

### 3. Package the game (for the launcher)

```powershell
# Windows
powershell -ExecutionPolicy Bypass -File Scripts\BuildGame.ps1
```

```bash
# Linux / macOS
bash Scripts/BuildGame.sh
```

Produces `dist-game/NeonVelocity-<platform>.zip` — the exact artifact the
launcher downloads and installs.

### 4. Run the launcher (dev)

```bash
cd launcher
npm install
npm start          # open the real Electron launcher
npm test           # updater unit tests (pure Node, no Electron needed)
```

To package the launcher installers: `npm run dist` (Windows NSIS / macOS DMG /
Linux AppImage via electron-builder).

### Single-file Windows `.exe` launcher (no Electron runtime)

`launcher-native/main.c` is a dependency-free Win32 build of the launcher
(neon owner-drawn UI, checks `updates/latest.json`, downloads + SHA-256
verifies + installs the game next to the exe, one-click PLAY). Build it with
[Zig](https://ziglang.org) cross-compilation — no Windows machine needed:

```bash
pip install --user ziglang
bash Scripts/BuildLauncherExe.sh     # Windows: Scripts\BuildLauncherExe.bat
```

Output: **`launcher/dist/NeonVelocityLauncher.exe`** (~250 KB). Double-click
it on Windows 10/11 — it auto-checks for updates on launch. The Release
workflow attaches this exe to every GitHub Release automatically.

## Controls

| Key | Action |
|---|---|
| **W A S D** | Move / drive |
| **Mouse** | Camera |
| **Left mouse** | Shoot pistol (on foot) |
| **Shift** | Sprint (on foot) |
| **Space** | Jump (on foot) / handbrake (driving) |
| **E** | Enter / exit vehicle |
| **R** | Reload |
| **H** | Horn |
| **Esc / P** | Pause menu |

## The game

- **Open world**: a deterministic 5×5-block neon city — honking traffic,
  wandering pedestrians, parks, plazas, parking lots and two landmarks
  (hospital NW, police station SE).
- **Missions**: pick up packages and beat the clock to earn cash. Every third
  job is a checkpoint race. Crime raises your wanted stars.
- **Police AI**: cruisers spawn and pursue; if they pin you, the bust meter
  fills — break away or it's a fine and a respawn at the station.
- **Day/night cycle**: full 24-hour sun with Lumen GI/reflections, volumetric
  fog, street lights and glowing facades that come alive after dark.
- **Full C++ HUD**: mission tracker, money/stars, health + ammo, speedometer,
  live minimap with police/mission blips, toasts, pause and end screens.

## The launcher & auto-updates

- One-click **Play / Update / Check** flow with progress, changelog and a
  live activity log.
- Checks `updates/latest.json` (or `beta.json` on the beta channel) on the
  GitHub repo; falls back to the latest GitHub Release assets automatically.
- Downloads are streamed with SHA-256 verification, then installed safely
  (staging folder + backup/rollback). The game version is tracked in
  `version.json` next to the game.
- The launcher itself updates via `electron-updater` (GitHub Releases).
- Settings: install folder, custom manifest URL, auto-check/auto-download,
  close-on-launch, stable/beta channel.

## Releasing

Push a tag (`v1.2.0`) or use the **Release** workflow manually:

- GitHub Actions builds the launcher for Win/macOS/Linux and publishes a
  Release with installers + a generated `latest.json` (real SHA-256 + sizes).
- The UE game build runs on a self-hosted runner with UE 5.4 (label `ue54`);
  set repo variable `HAVE_UE_RUNNER=true` to enable. Without it, attach a
  locally built `dist-game/*.zip` to the Release — the manifest is still
  generated correctly.

## Project layout

```
NeonVelocity.uproject        UE 5.4 project (module: NeonVelocity)
Source/NeonVelocity/         All gameplay C++ (city gen, vehicles, peds, HUD…)
Config/                      Engine/game config (Lumen, VSM, TSR, input…)
Content/SourceTextures|Audio Procedural asset sources (Scripts/generate_assets.py)
Scripts/                     GenerateProject (editor assets/map), BuildGame (package)
launcher/                    Electron launcher (main/preload/updater + renderer UI)
updates/                     latest.json / beta.json update manifests
.github/workflows/           CI (tests) + Release (launcher/game publishing)
```

## Troubleshooting

- **Play spawns you in an empty template room** — the default map wasn't
  generated. Run `Scripts/GenerateProject.bat|.sh`, then open
  `/Game/Maps/NeonCity` and press Play there.
- **Launcher says "update check failed"** — you're offline, or no game zip has
  been published to a Release yet. Playing your installed version still works.
- **UE compile errors about generated headers** — make sure every
  `*.generated.h` include is present (they are) and that you opened the project
  with UE 5.4.x; other versions may need a right-click → *Generate Visual
  Studio project files* first.

## License

MIT — see `LICENSE` if present, otherwise treat as MIT for this repo.
