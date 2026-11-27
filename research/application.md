# Application lifecycle and process controller

> Historical subsystem investigation. Descriptions of missing components, test counts and available evidence refer to the implementation at the time of this investigation. Later findings are documented in the other research files.

## Entry and frame path

`00402110` (WinMain) calls `004015B0`, pumps the window messages (`004110B0`) until active or a close request is latched, runs `00401760` while its process controller reports an in-range state, and always calls `004012C0`. It returns 1, including on initialization failure.

`004015B0` initializes engine bookkeeping, window, graphics with a 640x480 logical viewport and 0x80000-byte draw-buffer argument, 13/12 draw packet arguments, 60Hz timing, a data provider (0x6C allocated bytes, path ./data, registration ID 32), sound and mouse input, then configures four application process slots and requests slot 0. Negative statuses abort initialization. Positive statuses are not necessarily failures (e.g. original DirectSound creation failure can return a positive status).

`00401760` preserves ordering between loader pumping, input polling, update, draw, audio, packet flushing, draw-buffer selection, optional loader error drawing, timing wait, presentation, error transition request, frame completion and resource collection. The undefined `v2` at 0040176D is not fabricated as a meaningful value; the callee 0040D780 operates on loader globals and has a questionable inferred thiscall signature. The reconstructed backend has a parameterless loader pump. The optional error draw is a backend operation and must implement the original status/font checks.

## Process manager observed x86 offsets

| Offset | Inferred field | Evidence |
|---|---|---|
| +0 | vtable (observed in constructors) | 00401550, 00402A30 |
| +4 | flags (16-bit) | 0040FF10, 0040FFA0 |
| +6 | slot count (16-bit) | 0040FF10, 0040FF40 |
| +8 | current slot (16-bit, FFFF invalid) | 0040FF10, 0040FF40 |
| +10 | requested slot (16-bit, FFFF invalid) | 00401530, 0040FF40 |
| +12 | active process pointer | 0040FF40 |
| +16 | slot pointer table | 0040FF10 |
| +20 | phase counter (16-bit) | 0040FF40, 00402760 |
| +22 | auxiliary phase counter (16-bit) | 0040FF40, 00402760 |

Active process +4 is the controller backlink set before enter. The original process virtual callback offsets are +4 enter, +8 leave, +12 update, +16 draw, +20 finish-frame. These are semantic labels, not exact original names. The rebuilt class layout and vtable are intentionally not ABI-compatible. An explicit C++ reference passes the controller to enter instead of writing a raw backlink.

`flags & 2` schedules transition. `flags & 1` gates draw. The update callback runs unless both bit 4 and bit 8 are set, then bit 8 clears. The original initialization of the process table does not reset the phase counters until transition; reconstruction preserves that. Original shutdown clears the table pointer without resetting all scalar fields; the reconstruction clears its slot vector for safe post-shutdown queries. Callback return values that callers ignore have been changed to void where appropriate.

## Application state slots (inferred, not directly recovered pointer table)

- 0: startup (`CProcInit` observed in 00402750; 00402760 eventually requests 1).
- 1: main (`CProcMain` observed in 00402A50; its 00402AC0 requests 2 on nested process termination).
- 2: final (`CProcFinal` observed in 00402650; 00402680 eventually requests FFFF; close callback requests 2).
- 3: error (`CProcError` observed in 00402510; error latch requests 3).

The export declares `off_44C0D8` but does not expose a complete pointer array for the four slots. Treat this ordering as a strong inference to verify using the actual executable or IDB.

## Other implementation decisions

- Preserve original message numbers, low-word activation check, and flags. The application close method keeps only side effects because its caller does not need the ambiguous original return value.
- Screen settings parse through an injected profile reader rather than imposing a new INI parser; default height is computed from width. Actual window creation/logging/persistence remain backend responsibilities. `depth_bpp` is a provisional name for the second 16-valued graphics argument.
- Asset enqueue failures return the observed negative error code; global error-reporting side effects and original texture factory are not reconstructed here. Texture handles stand for original pointers.
- The frame clock reconstructs only observed counter operations, not OS wait semantics or timer initialization. `scale` retains the low 16-bit effect of the original multiplier on the 16-bit scaled tick delta.
- No gameplay is marked complete. No assembly-level or binary equivalence testing was possible with the text-only input. The supplied text should remain unchanged as the research reference.
