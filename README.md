# RAY-HOUND

An unofficial C++17 reconstruction and SDL3 port of **RAY-HOUND v0.93**, the mouse-controlled arena shooter by Hikoza T. Ohkubo (Hikware). Originally released in 2006, the game received its final update on June 16, 2012.

The project aims to preserve the original gameplay while replacing the Windows-specific Direct3D 9 and DirectSound backend with SDL3. The game logic is being reconstructed from the original x86 executable, with function addresses and unresolved behavior documented alongside the source.

**Status:** playable, work in progress. This is reconstructed source, not the original developer's source code or a matching decompilation.

| Title screen | Gameplay (stage 10) |
| :---: | :---: |
| ![Title screen](docs/screenshots/title.png) | ![Stage 10 gameplay](docs/screenshots/gameplay.png) |
| **Replay (stage 6)** | **High-score entry** |
| ![Stage 6 replay](docs/screenshots/replay.png) | ![High-score entry](docs/screenshots/high-score.png) |

*Screenshots captured from the SDL3 port using locally supplied original game data.*

> [!IMPORTANT]
> The original game data is required and is not included. This project is currently a private reconstruction; permission for public source, binary and screenshot distribution has not been obtained. See [credits and rights](docs/CREDITS_AND_RIGHTS.md) before publishing or redistributing it.

## Building from source

### Requirements

- CMake and a C++17 compiler (MSVC on Windows, GCC or Clang on Linux).
- [SDL3](https://github.com/libsdl-org/SDL/releases) 3.4.20 source, or an installed SDL3 3.4+ CMake package for a manual build.
- An extracted copy of the original RAY-HOUND **v0.93** (`rh093.zip`).
- Python 3 and FFmpeg for optional audio preparation.

Keep the original game and SDL3 outside the source directory:

```text
rayhound_source/
├── rayhound-decomp/   # This project
│   ├── CMakeLists.txt
│   ├── src/
│   └── tools/
├── rh093/             # Original game
│   ├── data/
│   ├── rec/
│   └── rh.exe
└── SDL3-3.4.20/       # SDL source (nested ZIP folder is supported)
```

All commands below are run from `rayhound-decomp/` (or your chosen local checkout name).

### Windows

Install Visual Studio Build Tools with the **Desktop development with C++** workload and CMake. In Command Prompt:

```cmd
tools\build-windows.cmd
build\Release\rayhound.exe --assets ../rh093 --mute
```

The helper configures CMake, builds the Release executable and runs the default regression suite. To include the local original replay and SDL smoke tests, run `tools\build-windows.cmd "../SDL3-3.4.20" "../rh093"`. It links SDL3 statically, so no separate SDL3 DLL is needed. If you move or rename the checkout, remove any old generated `build` directory before reconfiguring.

### Linux

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRH_BUILD_SDL=ON -DRH_SDL_SOURCE=../SDL3-3.4.20 -DSDL_SHARED=OFF -DSDL_STATIC=ON
cmake --build build --parallel
./build/rayhound --assets ../rh093 --mute
```

To use a system-installed SDL3 package, configure a fresh build directory and omit `RH_SDL_SOURCE`, `SDL_SHARED` and `SDL_STATIC`.

### Sound

The original sound effects are stored as OGG files. Convert them locally to PCM WAV before enabling audio:

```sh
python tools/prepare_assets.py ../rh093
```

FFmpeg must be available on `PATH`. On Linux, use `python3` if `python` is unavailable. Launch the port without `--mute` once conversion finishes.

The original files remain untouched. Saves and new recordings are stored in `rh_state/` by default; use `--state-dir PATH` to select a separate state directory.

## Controls

| Input | Action |
| --- | --- |
| Move mouse | Steer the fighter |
| Quick mouse movement | Boost and reflect enemy lasers |
| Left mouse button | Capture / release lasers |
| Right mouse button | Pause, if enabled |
| Escape | Pause, resume or return to the previous menu |
| F11 / Alt + Enter | Toggle fullscreen |
| Arrow keys / Enter | Menu navigation |

## Reconstruction status

The game can be built and played with the reconstructed entity system, player movement, enemy formations, projectiles, collision handling, scoring, effects, menus and stage progression. The SDL3 frontend loads the original textures and sound effects; the original save and replay formats are supported by the reconstructed codecs.

| Platform | Validation |
| --- | --- |
| Windows x64 (MSVC) | 11/11 default CTest checks passed on the developer's Windows machine before repository cleanup |
| Linux | 21/21 checks passed after repository cleanup in a fresh Release build; the unchanged gameplay baseline also passed ASan/UBSan. SDL smoke tests use dummy drivers and software rendering |
| Other platforms | Not tested |

The two supplied demo recordings round-trip byte-for-byte, and all 2,927 input frames produce matching tested state between the SDL3 frontend and a headless instance of the same reconstructed core. This verifies replay-file compatibility and renderer independence, not frame-perfect equivalence with the original game.

There are 222 original addresses in the [reconstruction map](research/reconstruction_map.tsv), including partial mappings. This is not a percentage of game completion. Exact gameplay behavior, x87 rounding, certain animations and blending operations, and compatibility with a real original `rh.sav` remain to be verified.

## Development

```text
include/rh/    Public interfaces and recovered x86 layouts
src/           Reconstructed game logic and SDL3 frontend
tests/         Core behavior and regression tests
research/      Original address map, binary evidence and test logs
tools/         Asset verification, audio preparation and replay diagnostics
docs/          Testing and distribution notes
```

The core can be built and tested without SDL or original game files:

```sh
cmake -S . -B build-core -DRH_BUILD_SDL=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core --config Release --parallel
ctest --test-dir build-core -C Release --output-on-failure
```

To enable the original replay and SDL fixture tests, add `-DRH_ORIGINAL_DIR=../rh093` when configuring the SDL build. To check the local game files against the reference manifest:

```sh
python tools/verify_assets.py ../rh093 --all
```

`rh_replay_inspect` exports frame-by-frame CSV traces for replay debugging. See [testing](docs/TESTING.md) and the [latest accuracy notes](research/accuracy_audit.md) for the diagnostic workflow. The [release checklist](docs/RELEASE_CHECKLIST.md) tracks the outstanding work.

When working on the reconstruction, keep known original behavior separate from inferred behavior and port-specific changes. Include the relevant original address, supporting evidence and a regression test where possible. Do not commit the original executable, extracted assets, recordings, save data or generated builds.

## Credits and distribution

- **Hikoza T. Ohkubo / Hikware** — original game, design, artwork and audio. The original game's README lists [hikware.com](http://www.hikware.com/) as the author's website.
- **[SDL](https://github.com/libsdl-org/SDL)** — platform, rendering, input and audio backend.

RAY-HOUND and its original contents remain the work of their respective rightsholders. This is an unofficial reconstruction and is not affiliated with or endorsed by Hikware. No public distribution license is asserted. See [credits and rights](docs/CREDITS_AND_RIGHTS.md).
