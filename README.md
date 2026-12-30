# ReSAMP

![](docs/images/samp.svg)

ReSAMP is a project that builds GTA San Andreas from source with the SA-MP 0.3.7-R5 client built directly into the engine: no hooks, no address patches, no loaders.\
It ships as a single native executable for Windows (x64), Linux (x64) and macOS (arm64), rendering through librw on Vulkan 1.1+

The single-player game was cut out, and sa-mp's client was ported into
the engine in its place.

The repository has no game files: you need your own GTA San Andreas 1.0 and SA-MP 0.3.7-R5's client files.

Goals: cross-platform, fixes and improvements, a base for modding and scripts.

## Status

The multiplayer is complete (0.3.7-R5).\
CLEO 4.4.4, SAMPFUNCS 5.7.1 and MoonLoader 0.26.5 come as plugins in `plugins` (`.dll2`, `.so2` on Linux and macOS, no MoonLoader on macOS yet):\
their scripts run as they are, with the opcodes and functions that touch the original's 32-bit memory or the cut single player left out, see
[unsupported opcodes](docs/unsupported-opcodes.md).

## Changes

### Engine

- Single player removed entirely.
- Windows, Linux and macOS, 64-bit builds only.
- Vulkan 1.1 or newer instead of Direct3D 9, on librw (through MoltenVK on macOS).
- Threads: a render thread draws a frame while the game does the next one, the network, the sound and the streaming have their own,\
  and the rest of a frame's work is shared between workers.
- The GPU culls and draws the map, what's hidden behind something isn't drawn.
- Models, textures and collision load in the background, so teleports, respawns and the server's objects don't stop the game.
- Collision reworked and optimised (a triangle BVH for col models, a finer ped grid, SSE sphere tests, cached bounds).
- Textures with the same pixels are in memory once, Vulkan's pipelines are cached on disk.
- Most high frame rate bugs fixed: the game logic runs at any frame rate as it does at 30 fps.
- Missing and broken files are named in the log and don't hang the game.

### Multiplayer

- Remote players and their vehicles are shown where they are now, not where their last packet left them.
- Those far away or out of sight cost less, `cl_remote_tickrate` and `cl_remote_hidden_physics` change how much.
- Servers' texts in many charsets or in UTF-8 (`cl_charset`), all text inside is UTF-8.
- `connect`, `disconnect`, `reconnect` and `nick` in the console, without a restart.
- Several copies of the game at once (`cl_multiprocess`).
- `syncrecord` records everyone's sync into `.rec` files for a server's NPCs.
- Without a server: `/car`, `/gun`, `/skin`, `/jetpack`, `/time` and `/weather`.

### Screen and controls

- Aspect ratios from 5:4 to 32:9, the HUD isn't stretched.
- Windowed, borderless and fullscreen modes, alt+tab no longer gives a black screen.
- Frame limits for the game, the menu and the unfocused window (`cl_fps_max`, `cl_fps_max_menu`, `cl_fps_max_unfocused`).
- Every key is a console command, with `bind`, `alias` and `.cfg` files as in Counter-Strike, see [binds](docs/binds.md).
- A [console](docs/console.md) on `` ` ``: every setting is a variable in it, the menu's too. They are kept in `console.cfg`, `autoexec.cfg` is for your own.
- F7 hides the chat, then the HUD too. F8's screenshots have the interface in them.

### Sound

- OpenAL Soft instead of DirectSound and BASS, server audio streams on libcurl.
- Optional: reverb, echoes of shots and explosions, sounds muffled by walls and water, 3D sound for headphones (HRTF).
- Far shots and explosions are duller and come later, the street is quieter inside a closed car.

### Mods and scripts

- Mod Loader built in, reads the `modloader` folder with its profiles and priorities. It merges data files and takes models, textures,\
  collision, animations, maps, sounds, `.fxt` texts, `.img` and `.img.zst` archives. Mods are switched and refreshed in the menu, most without a restart.
- CLEO 4.4.4, SAMPFUNCS 5.7.1 and MoonLoader 0.26.5 as plugins, without the [unsupported opcodes](docs/unsupported-opcodes.md).
- A C++ plugin API for libraries in the game's folder or its `plugins`, see [plugins](docs/plugins.md) and [the API](docs/api.md).

### Debugging

- A log, `console.log`, and a crash handler with the call stack, see [crashes](#crashes).
- A debug overlay (`dbg_overlay`): frame times, memory, pools, culling.
- The Tracy profiler in builds made with it.

## Graphics

Almost all of it can be turned off. The settings menu opens on F11, the same ones are in the console as `r_...`.

Ray tracing, on cards with ray queries:

- Soft shadows from the sun and the moon, sky occlusion.
- Reflections, ambient occlusion.
- Lights: street lamps, headlights, explosions, fire. They glow in the fog and the rain.

Without ray tracing:

- MSAA, CMAA2 and TAA.
- SSAO and GTAO ambient occlusion, screen space reflections.
- Volumetric clouds and their shadows, or RealSkybox (by JuniorDjjr), adapted. The sun's halo and the horizon's glow.
- Wet surfaces, puddles, rain splashes and rings.
- Smoke, dust and splashes without hard edges where they meet the ground.
- Tessellation of vehicles and peds.
- Grass, trees and plants that sway in the wind (SkyGFX's).
- Texture variation without repeats, from SkyGFX (needs `models/texdb.txt`).
- Sky without colour bands (skygrad).
- NVIDIA Reflex.

RealSkybox needs its own files, `realskybox/skybox.dff`, `skyboxes.txd` and `skyboxes.dat`, in the game's folder.

## Building

CMake with presets: `windows-x64`, `linux` and `macos`.

```sh
git clone --recursive https://github.com/1therealcloud/ReSAMP
cd ReSAMP
cmake --preset windows-x64          # or linux, macos
cmake --build build/cmake/windows-x64 --config Release
```

There are three configurations: `Release` is what the players get, `Mixed` is as optimised but keeps the checks, for playing and
measuring, `Debug` is for the debugger. x64 builds need a CPU with AVX2.

The executable goes to `build/binaries/<arch>-vulkan/<config>/`. `GTA_GAME_DIR` and `GTA_DEBUG_ARGS` set the debugger's working folder and
command line; `-DGTA_TRACY=ON` builds with the Tracy profiler.

On Windows the `windows-x64-shared` preset (`-DGTA_SHARED_LIBS=ON`) makes the libraries DLLs next to the executable: SDL3, OpenAL32, libcurl,
freetype, libogg, libvorbis, libvorbisfile, RakNet, zstd, iconv, luajit and BugTrap. It goes to `build/binaries/x64-vulkan-shared/<config>/`,
and needs the Visual C++ 2022 runtime installed. librw, imgui and Tracy stay in the executable.

On macOS (12 or newer) Xcode's command line tools, CMake and Ninja are enough. The game needs `libMoltenVK.dylib` (from
[MoltenVK's releases](https://github.com/KhronosGroup/MoltenVK/releases)) next to the executable, or an installed Vulkan SDK.

CI builds all three for Windows and Linux (x64) and publishes them as a nightly release from `master`. Release's symbols are an
artifact of its run. macOS (arm64) is built in Release only.

## Running

Put the executable in your GTA San Andreas folder together with SA-MP's client files.

The game's files are taken from the working folder, so a build runs without copying it, its plugins are found next to it:

```sh
cd "GTA San Andreas"
/path/to/ReSAMP/build/binaries/x64-vulkan/Release/gta_sa.exe
```

macOS: the builds aren't notarized, so a downloaded one has to be let through once, in the game's folder:

```sh
chmod +x gta_sa
xattr -dr com.apple.quarantine gta_sa libMoltenVK.dylib
```

Windows: launching via samp.exe\
On Windows you can also start the game with ReSAMP's own samp.exe launcher.

| Argument | |
|---|---|
| `-c` | start the multiplayer |
| `-h` | server host |
| `-p` | server port |
| `-n` | nickname |
| `-z` | server password |
| `-w` | start windowed |

Without arguments an empty game starts, with no server. To connect:

```sh
./gta_sa.exe -c -h 127.0.0.1 -p 7777 -n Player
```

### Compressed images

`imgzst` packs the `.img` archives, about half the size:

```sh
./imgzst.exe models/gta3.img models/gta_int.img models/player.img SAMP/SAMP.img
```

It writes `gta3.img.zst` and so on next to them and deletes nothing. The game reads a `.img.zst` only when the `.img`
isn't there, so remove the `.img` yourself. `imgzst -d` or `zstd -d` unpacks it back.

`--rdo 2` also changes the DXT textures a bit so they pack better, by another 15-30%. It can't be undone: 1 isn't seen, 2 is
almost not, from 3 on it is.

### Files

The game keeps its own in `GTA San Andreas User Files` in your documents:

| File | |
|---|---|
| `console.cfg` | the settings and the binds, the game writes it |
| `autoexec.cfg` | your own console commands, run once the game has loaded |
| `console.log` | the last run's log, `console2.log` and so on for more copies at once |
| `crashes` | the crash reports, Windows only |

### Crashes

On Windows a crash opens BugTrap's window with the reason, the registers and the stack. The report is saved by itself into `crashes`
as a `.zip` with the log and a minidump, the last 10 are kept. Attach it to an [issue](https://github.com/1therealcloud/ReSAMP/issues).
It has your computer's and user's names and its local addresses in it, and the minidump may have the server's password and other
programs' settings from the environment, so mind where you post it. The game sends nothing itself.

With `gta_sa.pdb` next to the executable the stack has the functions' names.

On Linux and macOS a message shows the reason, and the stack is in `console.log`.

## Authors

Cloud and Claude.

## Thanks

Almamu and the gtasa-pc-matching contributors, aap for librw, librwgta and SkyGFX, JuniorDjjr for RealSkybox and
SkyGFX Extended, LINK/2012 for Mod Loader, Silent for SilentPatch, OpenXRay for its BugTrap, the re3 and reVC teams, the SA-MP and open.mp
teams.
