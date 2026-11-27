# SDL3 frontend and asset integration

> Historical subsystem investigation. Descriptions of missing components, test counts and available evidence refer to the implementation at the time of this investigation. Later findings are documented in the other research files.

## Scope and evidence

The supplied SDL3-3.4.20.zip is a complete SDL source release. It was built as a static library on Linux, then installed into a temporary local prefix and linked into the frontend. The runtime reports 3004020 (3.4.20). No network dependency downloads or SDL2 fallback were used. The CMake source-subdirectory configuration was also configured successfully. Windows compilation and physical desktop execution remain untested; the build host lacks X11/Wayland development dependencies and a Windows toolchain. SDL's dummy video/audio drivers and software renderer were used for all runtime tests. The SDL library itself was compiled in Release; sanitizer runs instrument the reconstructed core and frontend, not all of SDL.

## Recovered data and rendering

- Original PE virtual address 0044C440: 18 atlas records, 36 bytes each. `include/rh/atlas.hpp` retains the raw source pixel rectangle and anchor fields. `00412DB0` rewrites those in the original runtime into relative corners and normalized UV coordinates; `Frontend::sprite` applies the actual affine matrix convention from `00412E80` and uses normalized texture coordinates. `00407520` is the untransformed pattern counterpart.
- Original PE VA 004416F8: indicator triangle (0,-9), (6,9), (-6,9). The SDL frontend uses the observed rotation and scale from `00404980`.
- `00405E40`: trail strip uses texture index 8 (char01.png), allegiance selects the horizontal half, and per-vertex alpha is retained. The renderer expands the strip to indexed triangles.
- `00406AB0`: capture pulse samples texture index 7 (char00.png). Its actual width is 128, so `GameSession` now supplies the original 1/128 UV factor, correcting the earlier estimate. The current SDL implementation clamps v coordinates; exact D3D texture addressing/filter state is still pending.
- `0040A630`: the arena uses radius 600, tiled clouds/honeycomb and a polygon perimeter. This port uses a convex clipping pass per tile, so it avoids gaps at the boundary without requiring texture repeat in SDL software rendering. Tint, tile animation, noise flash, original layer modulation and render pass order are approximate.
- Fonts: existing five `FontSpec` values are used to sample glyphs directly from the two original bitmap font textures. The title logo uses the original atlas's three pieces. HUD, menu layout and menu interactions are a functional reconstruction, not pixel-exact original screens. Destruction effect primitive 8 is approximated by a rotating line burst. Some loaded textures and atlas entries are not yet drawn.
- Original texture and sound pointer tables were extracted from the PE and are saved in `asset_atlas_evidence.txt`. The original game archive itself is excluded.

## Runtime

`rayhound` provides 640x480 logical rendering, a resizable window with letterboxing, F11/Alt+Enter fullscreen, a 60 Hz fixed simulation step, SDL relative mouse events, left-button capture, right-button pause, keyboard menu navigation, stage selection, option editing, replay catalog and playback, high-score table, name entry, and persistence. Escape pauses a live session and returns from a paused/replay session. The menu includes a high-scores entry as a port convenience. Unlike the Win32 cursor polling and recentering path, raw SDL mouse-motion events are accumulated per simulation step. Physical mouse sensitivity and input equivalence remain unverified. Default local state directory `rh_state` avoids writing into the original game directory. The frontend stores completed stage replays and save data using the existing session and persistence implementation codecs.

`tools/prepare_assets.py` converts the ten original OGG effects to 44.1 kHz mono signed PCM WAV locally with FFmpeg. SDL3 core loads all PNG textures directly, but not OGG. No SDL_image or SDL_mixer dependency is required. With WAV files present, `Audio` loads the ten effects using `SDL_LoadWAV`, converts to a common format, and uses 24 SDL audio streams bound to one playback device for overlap. The original DirectSound attenuation and voice allocation policy are not reproduced exactly. If no audio backend or no WAVs are present, gameplay can still run silently; use `--mute` to suppress audio initialization. `--require-audio` is an explicit test assertion.

## Testing

13 CTest checks pass: the 7 existing core targets, real replay fixture checks, SDL title smoke, SDL live gameplay smoke, SDL replay smoke, UI event-queue smoke, and SDL audio queue smoke. All 13 also pass in ASan/UBSan with leak detection enabled on the reconstructed code. UI test injects SDL keyboard and button events; it does not prove physical mouse capture on Windows. The software renderer generated actual framebuffer PNGs. Both full original replay streams were rendered in a separate full-stream smoke test (1501 and 1426 frames); they reached active gameplay and generated effects, scores, and sound cues. Full-stream logs precede the final minor indicator/UV and paused-frame-counter fixes; final regression suites passed after those fixes. This does not establish exact original gameplay equivalence. There was no execution of the original PE.

## Build and run

See the current build instructions in ../README.md. Supply your own extracted SDL3-3.4.20 and rh093 directories. The project is source-only; no original assets, SDL source, generated WAVs or original PE are bundled. Do not redistribute a modified game without the original author's permission.

## Follow-up: presentation fidelity

Build and run with the Windows video/audio/input backend. Compare original and port screens, deterministic RNG scheduling, frame/timer progression, input capture, collision outcomes, original replay results, sound mixing and draw passes. Resolve remaining approximations and produce a release candidate only after those checks.
