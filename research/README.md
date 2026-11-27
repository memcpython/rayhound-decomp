# Reverse-engineering notes

The reference executable is the original RAY-HOUND 0.93 PE32 image. Its hash and asset inventory are in `original_manifest.json`. Addresses are original virtual addresses, not locations in the rebuilt executable. The native C++ implementation is semantic rather than ABI- or instruction-matching.

- [Application lifecycle](application.md) and [application states](application_states.md)
- [Entity pools and object layout](entity_system.md)
- [Mouse input and player movement](player_input.md)
- [Enemies and projectiles](combat.md)
- [Collision, effects and scoring](collision_effects.md)
- [Game session and persistence](session_persistence.md)
- [SDL3 frontend](sdl_frontend.md)
- [Presentation and replay checks](presentation_replay.md)
- [Accuracy and reliability audit](accuracy_audit.md)

`function_index.json` indexes the supplied decompiler export; `source_paths.json` records embedded source paths. `reconstruction_map.tsv` is the address-to-source mapping, including partial mappings. Evidence files record selected static inspection results. Earlier investigation notes are historical and may be superseded by later binary evidence. The latest validation log is `validation.txt`. No original executable or asset files are included, apart from the separately identified documentation screenshots.
