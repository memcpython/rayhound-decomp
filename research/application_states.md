# Application states, sound and options

> Historical subsystem investigation. Descriptions of missing components, test counts and available evidence refer to the implementation at the time of this investigation. Later findings are documented in the other research files.

The source of truth is the supplied Hex-Rays text export of RAY-HOUND v0.93. All addresses below are original virtual addresses. Class/function semantics and C++ layouts are reconstructed, not ABI-compatible. No original executable or IDB was supplied. No actual asset decoding, GPU/audio backend or interactive gameplay is implemented in this investigation.

## Startup CProcInit (00402760)

| Phase | Observed action | Next phase |
|---|---|---|
| 0 | Increment counter | 1, same frame |
| 1 | Poll AppInfo (004011F0), which queues ten PNGs then waits and initializes patterns/save data | stay on status 1; fail on negative; otherwise 2, same frame |
| 2 | Initialize five font descriptors, assign error font after first succeeds | 3, same frame; fail on negative |
| 3 | Poll sound bank (0040B770) | stay on status 1; fail on negative; otherwise 4, same frame |
| 4 | Four calls to 0040B2E0 with menu IDs 4,5,6,7 | 5, same frame |
| 5 | Apply saved options (0040B910), request application process 1 | transition on next controller update |
| 6 | No further action here; error transition is controlled by outer frame loop | stays until external transition |

Failure resets auxiliary phase counter to zero. Same-frame fallthrough is important: replacing it with one stage per frame changes timing. Original init/final/error vtables are incomplete; their unused callbacks are modeled as passive, not asserted as proven original no-ops. The original process controller maps slot requests beyond the range to FFFF.

## Font and menu configurations

Five font texture objects, each 44 bytes apart, are at 45DC2C, 45DC58, 45DC84, 45DCB0, 45DCDC. The first is selected as error font after it is initialized. All font arguments are retained in startup_fonts. The texture indices are inferred from the AppInfo texture array beginning at +8: 45DBE8 = font00 and 45DBEC = font01. Font UV calculation (00410690) and actual drawing are still delegated. Menu configuration arguments are retained, including the shared table reference for IDs 4 through 6, the null table for ID 7, and float bit patterns 1093664768 = 11.0, -1024458752 = -120.0. Underlying menu object fields and resources remain unrecovered; coordinate names are provisional.

## Sound bank (0040B770, 0040B630)

State 0 initializes three groups with pairs (2,0), (8,8), (2,0), then queues two system sounds and eight game sounds. The exported string array aliases the second group of filenames; SCREEN MODE is a following unrelated string and is not queued. A failed enqueue returns -2147483646 without incrementing state. State 1 waits while loader pointer is nonzero, then sets state to -1 and returns loader status (including error). Other states return zero. Cleanup releases groups in order, then non-null handles in filename order, clears handles, and resets state. The original group initializer 0040E2D0 returns zero even if allocation fails; our service interface preserves its return contract but does not implement that allocator. Avoid retrying partially successful state 0 without cleanup; the original init moves to error on negative result.

## Options (0040B880, 0040B910, 0040B6A0)

Observed 12-byte record: signed 16-bit values at +0 (90 default), +2 (90), +4 (70), zeroed +6..7, bytes +8=1, +9=1, +10=FF, +11=FF. Normalize values by subtracting signed remainder modulo ten; clamp the first two to 0..100 and the third to 10..320. Volume zero controls group 2; volume one controls groups 0 and 1. Multiply by 0.0099999998 before converting to float. Set/clear only bits 0 and 1 in application flags, preserve all other bits, and copy bytes +10/+11 to runtime fields. The radius name is supported by squared-distance comparisons in player-related code (around line 5831), but exact menu terminology is not recovered. `Options` is a semantic object, not a binary save-file parser.

## Shutdown CProcFinal (00402680)

0: cancel loader (0040D690); 1: wait for loader pointer to clear; 2: release sound, clear error font, clear font texture references in the original five-object order, release AppInfo (textures/patterns/save data); 3: wait for dword_45E0EC to be zero; 4: request invalid process. Phases 0 through 3 fall through when appropriate, but 3 to 4 does NOT request exit until next update. Backend resource-release methods must tolerate partial initialization. The final process is separate from application-wide shutdown (see `application.md`).

## Nested main controller (00402A80, 00402AC0, 00402A10, 00402980, 00402970)

Main owns a process manager at original this+8. Enter initializes entity manager then configures 6 slots and requests 0. Update calls nested update ignoring its return; unless application flags bit 0x80000 is set, update scene transform and entities. When nested current >= slot count, request application final state 2. Draw order: nested draw, entity rendering, overlay packet ID 10. Finish order: nested finish, entity cleanup, reset two collision counts. Leave: nested shutdown, 00403080(0) (no selected mask bits), release root if present, release hit lists, destroy five pools in original order. Backends must tolerate missing objects and partial initialization. The reconstructed controller accepts externally supplied slot pointers, and tests provide mock slots. Original table begins at 44C25C with a pointer to 45DD68; other pointer entries are missing. Five named nested classes: CGmProcTitle, CGmProcGame, CGmProcOption, CGmProcPlayDemo, CGmProcReplay. Slot 0 as title is a strong inference (several classes request 0 on exit); the other slots, especially a sixth slot, are not treated as verified.

## Entity manager initialization (00403410)

| Pool index | Observed allocation size | Count | Candidate type |
|---|---:|---:|---|
| 0 | 204 | 1 | CChPlayer |
| 1 | 212 | 16 | CEmCore |
| 2 | 216 | 128 | CEmObj |
| 3 | 656 | 256 | CChShot |
| 4 | 220 | 512 | CEffBase variants |

Two hit lists are allocated with capacities 17 and 128, linked into global managers, then a 60-byte entity root is constructed. 00403240 sets flags to 7 and invokes 00403080 with 0x10000 (clear all selected pools). All allocation statuses are checked in order; no later initializer is called after a negative result. application-state implementation implements the call sequence, not concrete pool memory or object layout. Original root allocation failure is reported through 0040E710; backend is responsible for equivalent failure signaling.

## Tests and limitations

Both the application and state-controller test suites use explicit mock services, verify control flow and constants, and are not original-game behavioral comparison. `CProcError::draw` is delegated completely. Application process-slot setter added for sharing the application flag word with new process classes; call it before initialization. All semantic service names are provisional. The actual original rendering, data-provider, font, sound, entity and replay implementations remain outstanding. Original source code redistribution rights are not established by the export.

Next: reconstruct pool allocator, entity creation dispatch and base-class object tree; map entity IDs, allocation sizes, constructor writes, and ownership before implementing player or projectile behavior.
