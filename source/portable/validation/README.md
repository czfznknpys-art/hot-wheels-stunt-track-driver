# Portable build verification

This release contains the shared C11 game and three platform front ends. The Windows matching source remains separate. The Linux build requires SDL2. The web build uses JavaScript for storage, audio, timing and input. The Vita build uses VitaSDK services. Use original English data with private save copies.

## Evidence and limits

- coverage.tsv maps 791 original addresses to compiled C routines. The audit checks object symbols at -O0 and verifies three direct jumps to their target routines in the original executable. Some entries share implementations. The additional 73 PE import jumps are outside that count.
- The app links the game engine and the platform adapters. The separate models target includes extra recovered runtime and service functions for isolated testing. Mapping an entry to a model does not prove complete behavioral equivalence. See the evidence column for the tested scope.
- disc.txt and routines.txt cover original x86 comparisons, disc decoding and isolated fixtures. Some tests simulate operating system calls. The binary80 comparison checks selected arithmetic and trap cases. Host math libraries, x87 exception flags and alternate rounding modes can still differ. Live Windows exception handling is outside the portable tests. The original duplicate device release on failure remains suppressed.
- native-wasm.txt, vita-campaign.txt and replay.sha256 record the gameplay and save checks. The GCC, Clang, sanitizer, WebAssembly and Vita3K runs agreed on the replay log and all six save files. The extended and results tests use separate test entry points with the same Vita game library. The VPK contains the interactive entry point.
- arm.txt compares sampled RGB and state on seven courses with the host build. chromium.txt and sdl.txt cover browser and desktop smoke tests. No physical Vita or iPhone test was performed. This release targets little-endian machines with 32-bit int and IEEE floating point. It has not been validated on big-endian hardware.

## Repeat on Linux

Run from source with Python 3.12, GCC, GNU binutils, Make and the dependencies below. Set ISO to the English disc image, EXE to its STUNT.EXE and DATA to the prepared STUNT directory. The reference executable is required for comparison only.

    python3 -m pip install -r requirements.txt
    python3 portable/audit.py "$EXE" > coverage-check.tsv
    python3 verify_portable.py "$ISO"
    python3 portable/verify_models.py "$EXE" "$DATA"
    make -f portable/Makefile models replay wasm-replay media
    python3 portable/compare.py "$DATA" /tmp/stunt-portable --media
    make -C vita package compare DATA="$DATA"

The last commands also require Emscripten, Node and VitaSDK. See vita/README.md for the emulator replay procedure. For deterministic audio, the media replay seeds the random stream again after reopening the game. Normal startup retains the original clock-based seed.

The 26,525 rows in media.tsv match between GCC and WebAssembly. The columns are the zero-based tick, cumulative framebuffer hash sampled every 60 ticks, and cumulative stereo PCM hash computed each tick. These are 32-bit regression checks, separate from comparisons against the disc.
