# Phase 9 quick start - original menu layout and fidelity improvements

Extract this cumulative source ZIP into a **new** sibling folder `rayhound_phase09`, next to your existing `rh093` and `SDL3-3.4.20` folders. Do not copy the Phase 8 build directory; CMake caches absolute paths. The SDL ZIP may be double-nested now: the CMake wrapper detects it automatically.

From Windows CMD inside `rayhound_phase09`:

```cmd
cmake -S . -B build -DRH_BUILD_SDL=ON -DRH_SDL_SOURCE="../SDL3-3.4.20" -DSDL_SHARED=OFF -DSDL_STATIC=ON && cmake --build build --config Release --parallel
build\Release\rayhound.exe --assets ../rh093 --mute
```

Remove `--mute` after preparing the local WAV assets (`python tools/prepare_assets.py ../rh093`, requires FFmpeg). If you already prepared the WAVs in the same original folder, you can reuse them. The default save directory is `rh_state` relative to the working directory. Keep Phase 8's state separate or deliberately copy its `rh_state` into the new project. F2 still opens the port's optional dedicated high-score screen; F11 toggles fullscreen. The original stage arrows appear only after unlocking stage 11.

Phase 9 passes 16 Release and sanitizer CTest checks on Linux SDL3, including both complete original replay streams against the reconstructed headless session. Windows Phase 9 is not yet verified. See `research/phase09_notes.md`, `phase09_binary_evidence.txt`, `test_results_phase09.txt` and `reconstruction_map.tsv` for the exact scope. This is a working reconstruction with fidelity gaps, not recovered original source or a byte-identical port.

---

Historical instructions and phase notes follow. Phase 8 status statements refer to that earlier checkpoint.

# Phase 8 quick start — SDL3 frontend

This cumulative C++17 project now includes an SDL3 runtime. The Linux software-rendered smoke tests pass. A Windows executable is not included or verified. The original game assets and SDL3 dependency are deliberately not redistributed.

## Windows (Visual Studio 2022 C++ desktop workload + CMake)

Extract the three ZIPs into separate sibling directories, for example:

```
reverse-engineering/
  rayhound_phase08/     # this source tree
  SDL3-3.4.20/          # must contain SDL's CMakeLists.txt
  rh093/                # must contain data/, rec/, rh.exe
```

Open PowerShell in `rayhound_phase08` and run:

```powershell
cmake -S . -B build -DRH_BUILD_SDL=ON -DRH_SDL_SOURCE="../SDL3-3.4.20" -DSDL_SHARED=OFF -DSDL_STATIC=ON
cmake --build build --config Release
```

If you have FFmpeg and Python installed, convert the ten local sound assets (optional for running silently):

```powershell
python tools/prepare_assets.py ../rh093
```

Launch (Visual Studio multi-config generator):

```powershell
.\build\Release\rayhound.exe --assets ../rh093 --state-dir ./rh_state
```

For Ninja or another single-config generator, use the executable directly under `build/` instead. To skip audio, append `--mute`. If you already built and installed SDL3, you can instead use `-DCMAKE_PREFIX_PATH=<SDL installation>` and omit `RH_SDL_SOURCE`. SDL3 3.4+ is required for built-in PNG loading.

Controls: mouse movement and quick gestures, left-button capture/release, right-button pause, arrow keys/Enter for menus, F11/Alt+Enter fullscreen, Escape pause/back. Start directly with `--start 1`, or watch an original replay with `--replay ../rh093/rec/demo01.rec`. Saves and completed stage recordings are stored under the separate `rh_state` directory. Smoke mode does not write saves or replays.

## Validation

Configure with `-DRH_ORIGINAL_DIR=<absolute path to extracted original>` to enable the real replay and SDL smoke tests; generate the WAVs before configuring to also enable the audio check. Run `ctest --test-dir build -C Release --output-on-failure`. On the Linux build host, all 13 checks passed in Release and under ASan/UBSan, using SDL 3.4.20, software rendering and dummy video/audio devices. A direct SDL-source configure was also verified. See `research/phase08_notes.md` for precise limitations and `research/test_results_phase08.txt` for logs. Rendering/menu layout and original behavioral equivalence remain approximate, and Windows is not yet verified.

---

## Historical notes from Phases 1–7

# RAY-HOUND v0.93 reconstruction — phase 07

This is a portable C++17 reconstruction of selected application and engine-control logic from the supplied Hex-Rays text export and (Phase 7 onward) static inspection of the original executable. It is not the original source tree, a runnable game, or a finished SDL3 port. No external game assets or original executable are included.

## Build and test

Requires CMake 3.16+ and a C++17 compiler. From this directory:

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On Windows with Visual Studio generators, the test executable is typically `build/Release/rh_tests.exe` when built with the Release configuration. On single-config generators it is typically `build/rh_tests`.

## Implemented

- `src/process.cpp`: process selection, null process, transition callbacks, update gating, draw and frame completion, shutdown. All callback names are proposed names; the original binary's ABI is not reproduced.
- `src/app_main.cpp`: screen configuration defaults, startup sequencing, frame call order, WinMain loop, shutdown, activation, Escape, F11, Alt+Enter, and close request behavior.
- `src/app_info.cpp`: the ten initial PNG names and the three-state asynchronous asset startup sequence (0, 1, 255), texture release order.
- `src/frame_clock.cpp`: fixed/variable frame delta, tick scaling, integer counter wrapping and elapsed time. OS timer setup and wait are separate dependencies.
- `tests/test_main.cpp`: five Phase 1 test groups. Test services are mocks and are only compiled into the test program.

## Research artifacts

- `research/function_index.json`: all 927 exported function markers, exact source line ranges, lexical direct subroutine references, embedded paths and decompiler warning counts. This is not a full call graph.
- `research/reconstruction_map.tsv`: original addresses for 34 original functions or partial functions represented across both phases.
- `research/source_paths.json`: embedded error-source paths, including `.inl` and drive-prefixed paths, with referring function addresses.
- `research/phase01_notes.md`: verified layout, decisions and open questions.

## Limits

The original platform and game dependencies are explicit abstract interfaces (`AppServices`, `AssetServices`, `Process`). There are no production no-op backends. Implementing them and the actual process objects is required before producing a playable executable. Tests validate the reconstructed logic against source-derived expectations, not against the original executable. The export has 927 decompiled functions out of 1266 detected; there are missing function bodies and incomplete data tables. Original source licensing is not established by this export; obtain appropriate permission before redistributing reconstructed game code or assets.

## Phase 2 additions

- `include/rh/app_states.hpp`, `src/app_states.cpp`: startup and final process state machines, nested main process controller, five font descriptors, four menu configuration descriptors, async sound bank with ten filenames, settings defaults and normalization, and entity-pool initialization/teardown orchestration.
- `tests/test_states.cpp`: five new test groups covering options, sound loading/release, startup/shutdown, error paths, and nested process sequencing. Both test executables are registered with CTest.
- `research/phase02_notes.md`: source addresses, recovery scope, state diagrams, uncertainty and next steps.
- `research/test_results_phase02.txt`: build and test output. Phase 1 remains available in the same project.

To wire the state classes into a future concrete backend, construct `Application` with an empty slot vector, construct `CProcInit` and `CProcMain` with a reference to `app.flags`, construct `CProcFinal` and `CProcError`, then call `app.set_process_slots({&init, &main, &final, &error})` before `run()` or `initialize()`. Keep the process objects and their services alive for the entire application lifetime. The `CProcMain` constructor accepts exactly six nested process slots. The export only exposes the first pointer of the nested table, so callers must not treat provisional slot assignments as verified. `PassiveProcess` implements null callbacks for the state interfaces, not a playable game backend.

**Next phase:** actual entity pool and factory behavior (`00402DA0`, `00412860`, `004128E0`, `00412950`), object graph and collision-list ownership. SDL3 integration should follow recovery of the gameplay semantics.

## Phase 3 additions

- `include/rh/entities.hpp`, `src/entities.cpp`: fixed-capacity allocator, eight entity IDs across five pools, factory and callback dispatch, parent/child hierarchy, deferred cleanup, matrix operations, manager masks, hit-list storage and spatial queries. `EntityMainServices` bridges the Phase 2 lifecycle to this real manager; gameplay callbacks and rendering remain abstract.
- `include/rh/entity_layout32.hpp`: research-only x86 layout views with compile-time size/offset assertions. These are separate from native C++ objects; do not cast original memory to the native runtime classes.
- `tests/test_entities.cpp`: ten new test groups, including full 913-object capacity, recycling, failed initialization, traversal, transforms, query boundaries and integration with Phase 2. Three CTest targets (20 groups total).
- `research/phase03_notes.md`: original addresses, verified behavior, known offsets and unresolved semantics; `research/reconstruction_map.tsv` extends address-level mapping to 74 entries, including partial mappings and constructor metadata.
- `research/test_results_phase03.txt`: actual Release and ASan/UBSan output.

For integration, implement `EntityHooks` for real game behavior, create an `EntityManager` with those hooks, then subclass `EntityMainServices` to supply the three remaining platform/scene methods. Use that service in `CProcMain`. Keep hooks alive longer than the manager; do not throw or perform immediate destructive mutations during traversal. `spawn` returns null for unknown IDs, exhausted pools or failed initialization. Newly spawned objects have the observed 0xC1 flags; frame cleanup releases the initial traversal gate. Entity pointers are invalid after release. The exact original base destructor was not exported, so children-first deletion is a **provisional** native ownership policy, not confirmed original behavior. The original executable and data are still required for behavioral verification. No playable binary or SDL3 backend is included yet.

**Next phase:** player state and mouse input, including original `00403CE0`, `00404050`, `00403C60`, `004038F0`, and `004070A0`.

## Phase 4 additions

- `include/rh/player.hpp`, `src/player.cpp`: mouse button/relative input and repeat logic, six-byte replay sample routing, player controller, normal motion, boost, circular boundary, capture/release state transitions, targeting/reflection helpers, death/invulnerability, sprite descriptors, camera and collision gate. `PlayerHooks` connects this to the existing entity manager, while forwarding unresolved non-player callbacks.
- Expanded x86 player layout and interaction offsets in `entity_layout32.hpp`; native `Entity` gains shared projectile/enemy interaction fields for subsequent reconstruction.
- `tests/test_player.cpp`: ten Phase 4 groups. Four CTest targets (30 groups total). `research/reconstruction_map.tsv`: 106 address mappings, including partial/metadata entries.
- `research/phase04_notes.md`: original addresses, semantics, known uncertainties and integration instructions. `research/test_results_phase04.txt`: Release and sanitizer results.

To integrate: create a concrete `PlayerServices` and non-player `EntityHooks`, construct `PlayerHooks(services, other_hooks)`, then `EntityManager(player_hooks)`. Both services and hooks must outlive the manager. Spawn a player with a typed `PlayerSpawn` pointer (optional, valid for the synchronous initialization call), set it explicitly with `set_player`, center the camera for scene entry, and pass input/timing through the services. Real platform capture, sprites and audio, game timer callback, unknown collision callback, enemy/projectile updates and game processes remain unimplemented. Do not treat the boost ending condition (speed <=0, inferred from missing x87 flags), portable safety guards, or native state initialization as verified original semantics. The project is still not playable; original executable comparison and Windows build verification are pending.

**Next phase:** enemy core/object and projectile logic, including captured projectile acceleration, release movement, trail buffers and firing patterns.


## Phase 5 additions

- `include/rh/combat.hpp`, `src/combat.cpp`: reconstructed projectile update, capture acceleration and trail ring, enemy cores and formations, enemy object behavior, fire timing, spawn fade, movement/bounce, launch, reattachment and draw descriptors. `CombatHooks` supplies real callbacks for IDs 0x2000, 0x2001 and 0x3000 under the Phase 4 `PlayerHooks` decorator.
- `include/rh/entities.hpp`: native semantic state for projectile, core and enemy. `entity_layout32.hpp` now documents the 30 original trail records and core/object fields with offset assertions. Native `Entity` is not binary-compatible with the original x86 objects.
- `tests/test_combat.cpp`: 14 test groups including pool exhaustion and a 600-frame simulation using 16 cores and 128 enemies. Five CTest targets (44 groups total).
- `research/reconstruction_map.tsv`: 133 address mappings (27 new entries, including partial mappings); `research/phase05_notes.md`: source evidence, decisions, integration details and open questions; `research/test_results_phase05.txt`: actual build/test output.

To integrate, supply a concrete `CombatServices` and an effect/other `EntityHooks` implementation, then construct `CombatHooks(combat_services, other_hooks)`, `PlayerHooks(player_services, combat_hooks)`, and `EntityManager(player_hooks)` in that order. Keep all service and hook instances alive for the lifetime of the manager. Pass a pointer to a `CoreSpawn` when spawning ID 0x2000; the initializer consumes it synchronously and returns the actual number of created child objects through `created`. The original function pointer at +204 is abstracted as a `core_empty` event, not an original function address. Pass frame timing/arena/camera consistently to the two service interfaces. Clear both collision lists before each frame (the Phase 2 bridge already exposes reset); route projectile collision and player boost collision to the later collision implementation. Use `EnemyController::launch` only outside structural tree traversal; reattachment is owned by the finish hook. The services should be nonthrowing and should not immediately destroy or mutate tree links in callbacks. Score calculation, defeat audio selection, effects, indicator flash color, original RNG/seed scheduling, and missing collision callbacks remain incomplete. The <=0 enemy-speed condition and the target-facing x87 return are inferred. Exact original equivalence, Windows build, SDL3 integration and a playable executable remain unverified/unimplemented.

**Next phase:** collision routing and effects, including recovering what is possible about the missing 004035F0 and 00403AF0 callbacks and implementing source-supported effect lifetimes.

## Phase 6 additions

- `include/rh/effects.hpp`, `src/effects.cpp`: four effect IDs, lifetimes, draw descriptors, score popup formatting and clipping, and packed RGBA. `EffectHooks` integrates them with the existing object pool.
- `include/rh/collision.hpp`, `src/collision.cpp`: opt-in collision wrapper, two recovered impact callbacks, provisional missing dispatch and boost-launch policy, two four-entry combo tables, score awards and popup spawning. The scoring ledger is separate from pending original scene counters.
- `include/rh/entities.hpp`, `include/rh/entity_layout32.hpp`: native effect state and checked x86 effect layout views.
- `tests/test_collision.cpp`: 17 new test groups, including a 600-frame collision stress simulation and full 512-effect pool. Six CTest targets (61 groups total). `research/phase06_notes.md`, `research/reconstruction_map.tsv`, `research/test_results_phase06.txt`: source evidence, mapping, decisions and actual test logs.

Integration order: base hooks -> EffectHooks(effect_services, base) -> CombatHooks(combat_services, effects) -> PlayerHooks(player_services, combat) -> CollisionHooks(player, combat, player_services, combat_services) -> EntityManager(collision). All dependencies outlive the manager. Reset the score ledger at game start and both hit lists before update each frame. Supply the original frame-clock scaled ticks and score-popup option through collision.settings; use one RNG stream for effects and combat. With the new collision wrapper, enemy_defeated is a notification, not another score award. Old Phase 5 mock collision delegation remains available if you omit CollisionHooks. Original 004035F0 and 00403AF0 bodies are absent; list routing, boost launch, base-score vtable association and one effect termination condition are provisional. One contradictory color-fade condition is retained literally. Draw packets are semantic descriptors only. No original executable comparison, Windows compilation or playable build yet.

**Next phase:** game session/state logic, stage progress, scoring integration, menus, save data and replay file format. Use original executable/disassembly when available to resolve the missing collision and floating-point branches.


## Phase 7 additions — original executable available

- `include/rh/persistence.hpp`, `src/persistence.cpp`: original save/replay codecs, default settings and score table, game statistics, replay catalog and demo selection, MSVC-style RNG.
- `include/rh/session.hpp`, `src/session.cpp`: headless `GameSession`, stage/wave progression, timer adjustments, pause, HUD messages, high-score entry, title menu model, recording and replay playback, connected to the existing entity/collision/effect code. `SessionOutput` is a renderer/audio interface, not an SDL backend.
- Original binary verification corrects the boost formation lock and speed, projectile collision mask, exact-zero enemy braking boundary and confirms enemy base score, player boost termination, spawn-effect expiry, and nested process slot order.
- 18 new session/persistence test groups plus two new binary-correction regression groups. Seven normal CTest targets (81 groups) plus an optional original replay fixture target. Both real demo files round-trip byte-for-byte; the headless simulation consumes their input streams. Actual original gameplay equivalence remains unverified.
- `research/phase07_notes.md`, `research/phase07_binary_evidence.txt`, `research/original_manifest.json`, `research/test_results_phase07.txt` describe evidence, remaining gaps, and actual test outputs. The original executable/assets/replays are not redistributed. The original Japanese readme restricts unauthorized public/modified distribution; obtain permission before sharing a port publicly.

**Optional real replay compatibility test:** extract your own `rh093.zip` into a directory containing `rh.exe`, `data/`, and `rec/`. Configure CMake with `-DRH_ORIGINAL_DIR="<absolute path to extracted game>"`. Build and run CTest; this adds `rh_original_replay_fixtures`. No original Windows executable is run. `GameSession` can also be used from your own native adapter. See Phase 7 notes for save/replay APIs and exact compatibility limits. Earlier phase notes record historical uncertainty; Phase 7 evidence supersedes the verified items listed there.

**Next phase:** implement an SDL3 runtime and wire original textures, fonts, sound cues, and frame/input adapters to the actual game/session controller. No playable binary or Windows verification yet.
