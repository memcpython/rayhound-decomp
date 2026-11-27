# Test scope

The test suite includes core behavior, memory pool exhaustion, deterministic input,
file parsing, UI geometry, SDL event-driven integration, local audio smoke tests,
and exact byte round-trips of the two supplied original recordings. The full SDL
checks compare selected state fields every frame against a separate headless
instance using the **same reconstructed core**. This detects renderer side effects,
not a divergence from the original x86 executable. Dummy video/audio testing
cannot establish desktop visuals, audio quality or physical mouse behavior.

Use a new state directory for comparison. Back up original files; do not overwrite
original save data. To inspect the port's trajectory use `rh_replay_inspect` with
one local replay and a CSV destination. Compare measured original results only
when obtained from the original executable. Do not treat generated CSV values as
original expected values.

For sanitizer testing on GCC/Clang, configure a separate Debug build with
`-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"` and
`-DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"`, then build and run CTest.
The log in `research/validation.txt` record the actual tested configuration.
