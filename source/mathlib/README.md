# Offsets, scene access and runtime helpers

Run `PYTHONPATH=/tmp/isomod python3 mathlib/check.py /tmp/STUNT.EXE`. Link the C module with libm. All entries in map.tsv passed behavior comparisons. No exact Watcom byte comparison is available.

The offsets use the retail binary64 angle constant. The sine and cosine inputs and outputs use binary64, matching the emulator on the tested host. Two integer products reproduce the separate nearest-even 64-bit significand roundings of the x87 scale operations. Truncation returns INT32_MIN on overflow. Tests cover all 4096 angles in both routines for small and large distances, overflow cases and distances chosen to put coordinates near an integer boundary. Other math libraries or physical x87 processors can differ in the last bit of sine or cosine.

The scene helpers accept the selected instance directly. ThreadValues models the three consecutive fields starting four bytes into the original thread state. The remaining thread fields and retrieval of host thread storage are outside this API.

The retail formatter runs inside the ALP test. The portable wrapper uses bounded snprintf and the game's format. Generic formatting, startup, shutdown, heap, file and untested runtime helpers remain open. Original random generation already has a separate times module entry.
