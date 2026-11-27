# Release checklist

## Verified
- [x] Compile SDL3 frontend and dependency-free core on Linux.
- [x] Original asset hashes and demo replay round-trip checks.
- [x] Source-derived background RNG and animated HUD changes.
- [x] Pause options, mouse name entry, input reset, and save replacement safeguards.
- [x] Replay CSV diagnostic, build instructions, ignore rules and core CI definition.

## Must be completed before any public release
- [ ] Obtain explicit author permission for GitHub/source and binary distribution;
      agree on licensing and required attribution. Do not publish without it.
- [x] Compile the gameplay baseline on Windows/MSVC; 11 default CTest checks passed on the developer's machine.
- [ ] Rebuild the renamed source tree on Windows; test physical mouse, fullscreen, focus loss,
      audio, pause, save/reload and high-score entry.
- [ ] Compare original and port in the same display/option configuration, both demo
      replays and representative live stages; document original scores/timing and
      investigate the first divergence. The port's self-comparison is not this test.
- [ ] Verify remaining gameplay-specific functions, x87 rounding and draw/blend details;
      confirm original title intro, demo transitions and replay screen appearance.
- [ ] Verify an actual original `rh.sav` copy (not yet provided), including migration.
- [ ] Review all source/research files, local paths and disassembly notes for distribution
      rights and privacy. No original binaries, assets, replay recordings, or SDL3
      binaries should accidentally enter Git history. Do not rely solely on .gitignore.
- [ ] Run CI on Windows/Linux in an authorized private repository; the included workflow
      has not been run on GitHub. No publishing/release automation is included.
- [ ] Choose versioning and public license only after permission; do not label this 1.0 or
      fully faithful until the equivalence checks are complete.
