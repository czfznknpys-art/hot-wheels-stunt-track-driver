# Binary save files

Link `persistence.c` and `../times.c`. Pass an existing saves directory as the first argument. The host chooses the directory and initializes each destination before reading. The C functions return 1 on complete transfer and 0 on failure. Missing files preserve current state. Short reads update the prefix, including a partially read word, as the original does. A write replaces the file with the current record.

| Filename | Contents | Writer | Reader |
|---|---|---|---|
| times.dat | 12 groups of five time and identifier pairs, 480 bytes | 0041e1bc and reset 0041e100 | 0041e180 |
| onoff.dat | Seven little-endian 32-bit values, 28 bytes | 0041e1f8 | 0041e234 |
| wheel.dat | Byte span at 0048572c sized by 00485734, 240 bytes on disc | 0041fbd0 | 0041fc0c |
| tracks.dat | Scene byte span at 00486824 and length at 00486828, stride 160 | 0041eb8c | 0041ebdc |

Run `python3 check.py /path/to/game.iso` with a C11 compiler, pycdlib and Unicorn. The harness checks the original paths, modes, transfer sizes, addresses and data using simulated CRT file operations. The portable C side uses actual files in a temporary directory. All 192 reads, 48 round trips and 32 seeded score resets passed. The disc supplied initial times, switches and wheel data. It has numbered text track files, so the separate binary tracks.dat tests use generated data. The times routines retain their existing address entries in the parent source map.

With extracted data, run `python3 persistence/check.py STUNT.EXE EXTRACTED_ROOT` from the source directory. The separate command `python3 persistence/check_profile.py EXTRACTED_ROOT` tests alternating STP1 snapshots and all four editor slots using a temporary copy of the original save data and prepared GARAGE.BIN and GARAGE.MAP. It checks the serialized bytes, generation wraparound, checksum failure, bad record lengths and invalid wheel data. No existing snapshots are copied or modified.
