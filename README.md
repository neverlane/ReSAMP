# ReSAMP

![](docs/images/samp.svg)

ReSAMP is a project that builds GTA San Andreas from source with the SA-MP 0.3.7-R5 client built directly into the engine: no hooks, no address patches, no loaders.\
It ships as a single native executable for Windows (x64, x86), Linux (x64) and macOS (arm64), rendering through librw on Vulkan 1.3 or OpenGL 3.3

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

- Single player removed entirely.
- Windows, Linux and macOS, 32-bit and 64-bit builds.
- Vulkan 1.3 or OpenGL 3.3, on librw (Vulkan goes through MoltenVK on macOS).
- Most high frame rate bugs fixed: the game logic runs at any frame rate as it does at 30 fps.
- Aspect ratios from 4:3 to 32:9 in the settings (like exdisp.asi), the HUD isn't stretched.
- Collision reworked and optimised (a triangle BVH for col models, a finer ped grid, SSE sphere tests, cached bounds).
- Sound on OpenAL Soft instead of DirectSound and BASS, with reverb; server audio streams on libcurl.
- All text in UTF-8, converted where it enters and leaves the network.
- Frame limiter at the monitor's refresh rate, `/fpslimit` up to 1000.
- Proper windowed mode: `-w` starts in a window, alt+tab no longer gives a black screen.
- F7 hides the chat, then the HUD too.
- Sky fix (skygrad).
- Mod Loader built in, reading the `modloader` folder.
- CLEO 4.4.4, SAMPFUNCS 5.7.1 and MoonLoader 0.26.5 as plugins, without the [unsupported opcodes](docs/unsupported-opcodes.md).
- A C++ plugin API for libraries in the game's folder or its `plugins`, see [plugins](docs/plugins.md) and [the API](docs/api.md).
- A SAMPFUNCS-like console and a debug overlay.

## Graphics

Everything is optional and off by default. The settings menu opens on F11.

- Hardware ray tracing (ray queries) on Vulkan: shadows, reflections, lights and ambient occlusion.
- Soft ray traced shadows with temporal accumulation.
- SSAO and GTAO: ambient occlusion without ray tracing.
- SSR: reflections without ray tracing.
- Volumetric clouds and their shadows.
- God rays, volumetric light from street lamps and headlights.
- Wet surfaces, puddles and rain splashes.
- Tessellation of vehicles and peds.
- Texture variation without repeats, from SkyGFX (needs `models/texdb.txt`).
- RealSkybox (by JuniorDjjr), adapted.
- SkyGFX's wind plugin for models.
- NVIDIA Reflex.

## Building

CMake with presets: `windows-x64`, `windows-x86`, `linux` and `macos`.

```sh
git clone --recursive https://github.com/1therealcloud/ReSAMP
cd ReSAMP
cmake --preset windows-x64          # or windows-x86, linux, macos
cmake --build build/cmake/windows-x64 --config Release
```

`-DGTA_RENDERER=VULKAN` picks Vulkan (the default is `GL3`, on macOS `VULKAN`), `-DGTA_RENDERER=METAL` librw's native Metal backend (macOS only).
The executable goes to `build/binaries/<arch>[-vulkan|-metal]/<config>/`. `GTA_GAME_DIR` and `GTA_DEBUG_ARGS` set the debugger's working folder and
command line; `-DGTA_TRACY=ON` builds with the Tracy profiler.

On macOS (12 or newer) Xcode's command line tools, CMake and Ninja are enough (`brew install cmake ninja pkgconf sdl3 freetype fontconfig libvorbis`). The Vulkan build needs
`libMoltenVK.dylib` (from [MoltenVK's releases](https://github.com/KhronosGroup/MoltenVK/releases)) next to the executable, or an installed Vulkan SDK
(`brew install molten-vk vulkan-loader`); Vulkan goes through MoltenVK there. `-DGTA_RENDERER=GL3` is Apple's own OpenGL, or ANGLE's
OpenGL ES 3 on Metal when its `libEGL.dylib` and `libGLESv2.dylib` are in the game's `angle/` folder.

CI builds Release with every renderer for Windows and Linux (x64) and macOS (arm64), and publishes it as a nightly
release from `master`. The other configurations are built by hand: Actions, build, Run workflow.

## Running

Put the executable in your GTA San Andreas folder together with SA-MP's client files.

The game's files are taken from the working folder, so a build runs without copying it, its plugins are found next to it:

```sh
cd "GTA San Andreas"
/path/to/ReSAMP/build/binaries/x64-vulkan/RelWithDebInfo/gta_sa.exe
```

macOS: the builds aren't notarized, so a downloaded one has to be let through once, in the game's folder:

```sh
chmod +x gta_sa
xattr -dr com.apple.quarantine gta_sa libMoltenVK.dylib
```

Windows: launching via samp.exe\
On Windows you can also start the game with ReSAMP's own samp.exe launcher.

macOS: `./gta_sa -w` from a terminal, or from Finder. A game in Desktop, Documents or Downloads asks for access to
its folder when started from Finder: allow it once, or keep the game elsewhere.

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

## Authors

Cloud and Claude.

## Thanks

Almamu and the gtasa-pc-matching contributors, aap for librw, librwgta and SkyGFX, JuniorDjjr for RealSkybox and
SkyGFX Extended, LINK/2012 for Mod Loader, Silent for SilentPatch, the re3 and reVC teams, the SA-MP and open.mp
teams.
