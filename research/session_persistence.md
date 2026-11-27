# Game session, persistence and binary verification

> Historical subsystem investigation. Descriptions of missing components, test counts and available evidence refer to the implementation at the time of this investigation. Later findings are documented in the other research files.

## Inputs and provenance

- Existing collision/effects source tree and Hex-Rays 9.4 export (`Pasted text(2).txt`).
- User-supplied original `rh093.zip`, dated June 16, 2012. Its executable is PE32 x86, image base 0x00400000, 385,024 bytes. The address ranges and instruction bodies examined match the decompiler export. The archive has ten PNG assets, ten mono 44.1 kHz Vorbis sounds, and two demo replays. No original save file was present.
- `original_manifest.json` lists SHA-256 hashes, actual PNG dimensions/color types, audio metadata, replay header fields, and executable imports. `collision_session_evidence.txt` contains selected static disassembly and table words. The executable was not run; this is static binary evidence, not original runtime comparison.
- The original Japanese readme's copyright section restricts unauthorized commercial use, public distribution, and distribution of modified versions. This cumulative package deliberately contains only reconstructed code and research, not original game binaries, assets, or replay fixtures. Obtain the author's permission before publishing the reconstructed source or modified game.

## Newly verified earlier assumptions

| Address | Original executable evidence | Cumulative change |
|---|---|---|
| 004035F0 | TEST node flags, 05h; TEST chara flags, 02h; allegiance 0100h selects list at 44C284 with 4032D0, otherwise 44C278 with 403550. | Existing list routing confirmed, skip mask corrected to 5. |
| 00403AF0 | Hit owner parent compared to player +184 if nonzero; accepts enemy state +176 <5; stores parent at +184; calls 405780 with player world angle +96 and boost speed +168. | Added native boost-parent lock; launch uses current speed, capped by enemy controller at 700, not a constant 700. Original +184 is a pointer word, not float. |
| 004041E1 | FCOM zero; FNSTSW AX; TEST AH,41h; JP positive branch. | Previous player boost termination <=0 is confirmed for finite inputs. |
| 00405BEC | FCOM zero; FNSTSW AX; TEST AH,05h; JP movement branch. | Enemy braking termination is strictly negative. At exactly zero, source scales velocity to zero without setting the reattachment flag. Preserved that unusual boundary. |
| 00404450 / 00441680+44 | Enemy vtable slot points at MOV EAX,64h; RET. | Base score 100 is verified, not a guess. |
| 004069D0 | FCOM constant 3.0, TEST AH,41h; positive branch marks deletion. | Spawn-effect expiry strictly >3 is confirmed. |
| 0044C25C / 00407930 | Five object pointers followed by null, title action dispatch to indices 1 through 5. | Slots 0 title, 1 demo, 2 replay, 3 options, 4 game, 5 exit/null. Concrete UI process transitions not yet all ported. |

## Session behavior

`GameSession` wires actual entity, player, combat, and collision hooks in a native, headless coordinator. The optional `SessionOutput` sink receives sprites, trail strips, effects, sounds, and HUD descriptors; it is not an implemented renderer. No original Direct3D or DirectSound calls are made. `start_live`, `start_replay`, `step`, `draw`, `pause`, `submit_name`, and `finish` are the native integration API. Default timing is 1/60 s per frame and one game tick per frame. A session is explicitly headless if no output sink is supplied. The stage controller and menu model can be used independently.

- 004084C0: total enemies = 6 * stage + 4; concurrent formation slots = min(6, floor(stage/5)+2). At most six tracked sectors. Stage 1 has 10 enemies, stage 6 has 40, stage 10 has 64, stage 50 has 304. Formation allocation uses actual number created, not requested count. 00408310 uses remaining * min(1,2*(1-remaining/total)), truncated and floored at 1; random angle in first 60% of sector; radius 30–70% of arena radius; independent orientation. The port limits stage to 10921 to avoid overflow of original 16-bit count; title selection is capped at 50 as in the source.
- 00408450: refill at one-second intervals, timer resets to zero rather than carrying excess; generation checks replace original raw core-completion pointer callback. 004082F0: stage complete only when unspawned count and enemy-object pool are both zero.
- 00408DF0 / 00409020 / 0040B1C0: 7200 ticks (120 seconds) at start, hit queues -600 ticks, successful stage queues +2400 ticks (40 s), time adjustments apply at most 19 ticks/frame, timer is clamped 0–14400. Stage clear takes precedence over timeout. A completed stage increments stage number immediately and finalizes that stage's recording. Countdown and elapsed tick increments are active-phase only.
- 0040A260: stage bonus = clamp(1000*(3*initial enemy count - (stage start time-current time)/60),0,50000). Although the source calculates/stores this bonus, the observed normal clear-message branch jumps from phase 2 directly to phase 5, bypassing score-add phase 3. This implementation computes and exposes the bonus, but does not award it on that path. No speculative bonus award.
- 00409760 / 00409940 / 00409B10: ready/go, stage clear, game over and high-score qualification; semantic overlays preserve the major timing intervals. Frame-exact fade/scroll, stage-entry scene fade, pause-menu animation, HUD RNG consumption, HUD animated counters, original option screen and title/replay presentation remain unported. Input-ready transition is applied in the same native step as overlay completion, not a verified exact original frame. Demo/replay interruption policies are still approximate.
- 004076E0 / 00407930: unlock starting stage 10 after furthest stage >=11, additional multiples of ten up to 50. Menu labels from 0044C2C0 pointer table: START, REPLAY, OPTION, EXIT. Pause labels CONTINUE, EXIT. Name characters from 00441B8C: `ABCDEFGHIJKLMNOPQRSTUVWXYZ@%&+-/!?.0123456789_`. Three-character name submission, original on-screen keyboard not implemented. Idle title menu selects demo after >16 s.
- One MSVC-style 15-bit RNG stream shared between wave/enemy/effect consumers. Native RNG ordering outside these modules, HUD random calls, x87 rounding, scene fades, and original engine callback ordering are not fully reconstructed. Simulated original replay outcomes are NOT claimed to be identical to original game.

## Persistence formats

`persistence.hpp` / `persistence.cpp` implement explicit little-endian reads and writes, not native packed-struct casts. The original `rh.sav` v0.93 is 304 bytes:

| Offset | Meaning |
|---:|---|
| 0 | `RHSV` magic (4 bytes) |
| 4 | version word 93 |
| 6 | reserved byte |
| 7 | byte transform seed |
| 8 | total length, 304 |
| 12 | sum of plaintext bytes from offset 16 to end |
| 16 | options length 12, statistics length 16, high-score record length 24, record count 10 (4 words) |
| 24 | three relative 32-bit block offsets: 36, 48, 64 |
| 36 | options block |
| 48 | aggregate statistics block |
| 64 | ten 24-byte score records |

Transform: for each byte, seed = (seed + delta[seed & 7]) mod 256, then XOR byte with seed, delta = [201,62,215,79,146,161,3,38]. Same function reverses it. This is a simple game-save encoding, not cryptographic security. Decoder accepts original version range 90–93 and legacy shorter blocks by copying prefixes into defaults, but rejects out-of-range block offsets and lengths. No original save fixture is available; synthetic round-trips and malformed-input tests pass for all 256 seeds. Actual original application save load/write compatibility is not yet demonstrated.

Replay `RHRC` header is 52 bytes, followed by 6 bytes/frame. Version 91–93; size and frame count, RNG seed, header offset, gesture threshold, stage, remaining ticks, points, player position (two float32 values) and velocity (two float32 values). Frame = signed little-endian dx/dy words, then one held and one pressed button byte. Exact decode/encode verified for both supplied v0.91 demos. Original writer's nominal payload cap 87480 conflicts with 87484-byte total allocation/read size; native cap deliberately uses 14572 frames (87484 bytes total). Original 0.90 replays are rejected, matching original loader. The current reader accepts 52-byte header layout only; other versions within the accepted range have not been independently fixture-verified. List replay files with `list_replays`, open with `open_replay`, choose a demo with `choose_demo` (up to 16 entries, random start, cyclic valid search). The replay menu capacity is 100; native directory order/long filename handling differs from Win32 short-file-name semantics.

The session exposes `save_data()` and `completed_replays()`. To persist, caller creates `rec/` and uses `write_bytes(rec / stage_replay_name(r.header.stage), encode_replay(r))`, and uses `write_bytes("rh.sav", encode_save(session.save_data(), seed))`. The file writer writes directly to a supplied path; it is not a transactional save system. `finish()` aggregates live-run stats once, skips replay stats, and discards unfinished recordings. `start_live` and `start_replay` reset the current world; call `finish()` first if preserving stats for a previous run. No automatic file writes during simulation or tests.

## Tests and fixture reproduction

Build with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRH_ORIGINAL_DIR=PATH_TO_EXTRACTED_RH093` then `cmake --build build --config Release` and `ctest --test-dir build -C Release --output-on-failure`. The optional fixture check reads the two demo files from the original directory, validates the header, requires byte-identical decode/encode, and steps the simulation for all original input samples. It checks finite player positions and all pool capacities. Without the option, the seven normal CTest executables still run. The two original files are not included in this archive.

## Remaining work

SDL3 graphics/audio/input backend and original rendering tables, complete menu/replay screens, original asset decoding and draw order, frame-exact timing and RNG, original base destructor and other missing function bodies, and Windows build/runtime comparison. A playable binary has not yet been produced. See test log for exact fixture results; they demonstrate format and simulated execution, not exact original game behavior.
