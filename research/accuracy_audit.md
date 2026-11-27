# Accuracy and reliability audit

The accuracy audit compared the earlier presentation implementation with the supplied
RAY-HOUND 0.93 PE32 executable, decompiler text, original textures and original
README. This is static analysis, not a run of the original x86 program.

## Fidelity fixes

- 0040A370 initializes two background angles and two UV pairs via six calls to
  the MSVC RNG. 0040A410 advances the UVs, decays hit-flash strength, consumes a
  conditional flash-coordinate sample and two shake samples while the strength
  exceeds 0.8. The game loop updates the background before the character walk.
  This is important: omitting these calls changes future enemy/effect randomness.
  Background initialization precedes the replay RNG seed. `scene.cpp` implements
  these state transitions; SDL rendering uses the recovered scrolling textures,
  tint, flash and shake. Original Direct3D blending and exact x87 rounding remain
  unverified. The port limits public dt inputs to avoid pathological updates.
- 00409E50 increments the visible enemy count by one after a four-tick delay
  and snaps down to the actual count on kills. The hit penalty display uses
  a 128-tick timer with a bit-4 blink. `HudMotion` records these states; the
  headless state digest includes them and background motion.
- Recovered UI data from the original PE: 0044C358 (12,11,12,11 rows),
  0044C360 (BACK/END x offsets -56/+56, y160), 0044C390 character button
  template, 00441B8C 46-glyph alphabet. Origin (320,182), 40-pixel pitch.
  The name screen supports the original mouse grid plus port keyboard convenience.
- 0044C3A8 / 0044C3C0: pause buttons at relative y=-56/0, labels CONTINUE/EXIT;
  0040AE70 places them at (120,412), and 0040BF20 places the pause option panel
  44 pixels right of normal. 0040AC70 includes the pause overlay and label.
  Native button sprites and semantic option controls replace generic buttons.
- 0040BB00 / 00408750: invalidate a recording if gesture threshold changes or
  recording is disabled. Apply normalized options on resume, without mutating
  replay inputs. SFX master controls both menu and gameplay sounds; BGM option
  is retained but no BGM asset is present. Clear stale cursor/input state on
  live-mode entry, pause transitions and focus loss.

## Native safety and release improvements (not original code)

- Write a temporary sibling payload before replacing a save/replay; use POSIX
  rename or Windows MoveFileExW replacement. Preserve unreadable/invalid saves
  rather than silently overwrite them. No claim of crash/power-loss durability.
- Retry replay writes before marking them written, validate numeric CLI input
  with from_chars, reject extreme initial replay coordinates, sort local replay
  catalogs, sanitize labels. CLI and menu reject empty playback streams.
- Add dependency-free CTest regressions, expanded SDL mouse interaction tests,
  `rh_replay_inspect` CSV tool, local hash verifier, README, Windows build helper,
  Git ignore rules and a core-only Linux/Windows GitHub CI definition. The workflow
  has not been run on GitHub. No upload/publish workflow or public license added.

## Results

21/21 CTest checks in Release and ASan/UBSan Debug builds on Linux with SDL3
3.4.20 (SDL library itself not instrumented), dummy audio/video, software render.
23/23 manifest items match, including 20 original assets, 2 demos, and executable.
Both original replay files round-trip byte-identically and all 2927 input frames
match selected state digests between SDL and a separate headless reconstruction.

| Replay | Input frames | Port score before RNG fix | Port score after RNG fix | Remaining ticks after RNG fix | Hits |
| --- | ---: | ---: | ---: | ---: | ---: |
| demo01 | 1501 | 169400 | 53800 | 4059 | 3 |
| demo02 | 1426 | 246100 | 246500 | 2456 | 3 |

These are port results, not original scores. The changes illustrate why the
previous self-comparison cannot establish original-game fidelity. The first
actual original/port divergence remains unknown. CSV traces enable that work.

## Remaining release blockers

The original Japanese README prohibits unauthorized public and modified
redistribution. Permission covering the reconstruction must be obtained before
GitHub publication; excluding original assets is not sufficient. No permission
has been provided. The gameplay baseline subsequently compiled under Windows/MSVC and passed all 11 default CTest checks on the developer's machine. Physical mouse/audio/fullscreen testing remains unverified.
Original executable was not run here. Exact gameplay, Direct3D visuals, title
intro, transitions, replay UI, remaining game-specific functions and original
save compatibility still require validation. See docs/RELEASE_CHECKLIST.md.
