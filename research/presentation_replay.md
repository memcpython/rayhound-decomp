# Presentation fidelity and replay verification

> Historical subsystem investigation. Descriptions of missing components, test counts and available evidence refer to the implementation at the time of this investigation. Later findings are documented in the other research files.

## Evidence and implementation

The supplied original 0.93 executable and Hex-Rays export were inspected statically. The initial SDL3 implementation compiled and launched on Windows. The presentation changes described here were tested on Linux.

- Title menu: original six descriptors at 0x44C2C0, four visible controls at (120,64) + 48*n, two stage arrows only when stage 11 is reached. Unlocked origin (120,40). Draw original atlas pattern 6 and arrow patterns 8/9 rather than fabricated rectangles. Original logo atlas fragments drawn at y=300. Score table at (320,40), font 1, 24 pixel row spacing. Rank/score/stage formatting from 0x4073B0, progressive character reveal; skip by clicking blank area. Full title intro and exact color fade remain incomplete.
- Options: nine groups at 0x44C6F0, 17 controls at 0x44C780, exit descriptor at 0x44C918. Two columns, native button atlas, recovered value changes and colors. Screen mode uses SDL fullscreen; port-specific keyboard navigation remains. Score reset is armed and committed by EXIT, Escape cancels the pending reset. No original save is overwritten unless the user deliberately points the port at that directory.
- Font rendering: original fixed glyph advances, nearest-neighbor font filtering, blank spaces advance without sampling the atlas. This avoids neighbor bleed. Button-state colors and per-channel modulation use 0x40B3B0/0x40B530/0x40B310. Exact D3D sampling and blending are not replicated.
- HUD: recovered score/time positions, tick display, enemy markers, colors and stage-ready overlay clipping. Enemy marker count is immediate rather than original animated buildup; background and flash effects remain approximate.
- Input: 640x480 default window, SDL relative system scaling hint, held-button resync on relative-mode changes, double-precision 60 Hz accumulator, reported fullscreen errors. Replay exit uses actual samples consumed rather than frontend frame count.
- CMake: detects an extraction wrapper containing a same-named SDL source directory. The supplied nested path resolved successfully in a new source configuration; the full fresh SDL configuration was interrupted by the execution time limit. Actual build links against the previously built SDL3 3.4.20 package from the supplied source.

## Verification

Release and instrumented Debug builds of the reconstructed C++ code passed all 16 CTest checks. Includes 13 presentation assertion groups, SDL event-queue tests (mouse hit geometry, option selection, reset cancellation, menus, pause), audio queue smoke, original replay round-trips and full-stream comparison.

`--verify-replay` (with `--smoke N --replay FILE`) creates an independent headless session. Every frame compares a deterministic digest of selected status, timing, RNG, replay cursor, entity counts and state, positions, movement, effect parameters, and camera/player velocity. All 1501 and 1426 input samples were consumed with matching digests on every frame. This tests that drawing does not change those gameplay fields. It is not a comparison with the original executable, not a complete serialization of all runtime state, and not proof of replay fidelity. Known missing original HUD/background RNG consumption and incomplete stage/menu effects remain.

Original demo01: 1501 samples, score 169400, final digest 10584341764436886365.
Original demo02: 1426 samples, score 246100, final digest 3670096167451086219.
Scores above are from the reconstruction, not measured original scores. No original Windows execution, Windows compilation of these presentation changes, physical mouse, hardware renderer, or audible audio comparison was available in this environment. Full replay/menu/name entry/pause rendering and original intro still need comparison and refinement.

The original assets, binary and SDL dependency are not distributed in this source ZIP. Keep the reconstructed project private unless you obtain permission from the author.
