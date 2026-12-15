# Stunt Track Driver · Portable C

A reconstruction of the English PC game with a shared C11 engine for Linux, WebAssembly and PlayStation Vita. This repository contains the portable source, Vita launcher artwork, replay inputs and validation reports. The original game data, saves, compiled releases and separate Windows matching project are excluded.

## Play on PS Vita

**[PS Vita installation guide](source/vita/README.md#install)** — Build the VPK or use an existing one, prepare your game data, and transfer both over USB or FTP with VitaShell.

## Decompilation

The project began with the English Windows release of *Hot Wheels Stunt Track Driver*. The [executable inventory](source/functions.tsv) contains 864 entries. Of those, 791 are game and runtime routines and 73 are jumps to Windows services. Function names and types were inferred during reverse engineering.

**Windows reconstruction.** A separate x86 build reproduced the original 501,248-byte `STUNT.EXE` byte for byte. It compiled 740 entries with Watcom compiler profiles and 51 with GCC. Together they matched 169,949 instruction bytes. The build depended on customized compiler behavior, original addresses and calling conventions, and assembly for imports and layout. The [per-entry hashes](docs/windows-matches.tsv) refer to that separate build. Its source paths are relative to the Windows recovery tree.

SHA-256 of the original and rebuilt English executable

```text
a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850
```

**Portable C in this repository.** The [coverage table](source/portable/validation/coverage.tsv) maps all 791 addresses to C implementations. Some routines share code, and some runtime models run only in isolated tests. The playable ports use native platform services and run without the Windows executable.

To follow one routine, look up `00410011` in both tables. The Windows table gives its original byte range and hash. The portable table points to `decode` in [jam.c](source/jam.c), where you can inspect how the game decodes compressed video. The [disc results](source/portable/validation/disc.txt) record comparisons against the original.

## Build from the repository root

Use Linux, GNU Make and a C11 compiler. The core and replay targets compile without game data.

    make -j4 core models replay

| Target | Additional tools | Output |
| --- | --- | --- |
| `make sdl` | SDL2 development headers and pkg-config | `build/stunt` |
| `make browser` | Emscripten and Node.js | `build/browser/` |
| `make vita` | VitaSDK with VITASDK set and Python 3 | `build/vita/STUNT.vpk` |

## Supply the game data

Use an existing prepared STUNT folder or extract your English disc into a new directory. Back up existing saves before replacing data.

    python3 -m venv .venv
    . .venv/bin/activate
    python3 -m pip install -r source/requirements.txt
    python3 source/vita/prepare.py "/path/to/disc.iso" STUNT

The prepared folder should contain DATA, MENUDATA and SAVES.

- **Linux** — Run `./build/stunt "$PWD/STUNT"`. See the [controls](source/portable/sdl/README.md).
- **Browser** — Run `python3 -m http.server 8088 --bind 127.0.0.1 --directory build/browser`, open [localhost](http://localhost:8088), and choose STUNT.
- **Vita** — Copy STUNT to `ux0:data/STUNT` and install the VPK. See the [Vita guide](source/vita/README.md).

## Verification

CI compiles the portable libraries and replay harness without proprietary data. With prepared data and Emscripten, compare desktop and WebAssembly replays using disposable saves.

    make replay wasm-replay
    python3 source/portable/compare.py STUNT build

The [validation guide](source/portable/validation/README.md) explains how to repeat the tests. The [Vita3K campaign](source/portable/validation/vita-campaign.txt) reproduced the desktop and WebAssembly replay log and six save files. These checks cover specific inputs and paths. Floating-point edge cases, Windows exception handling and physical Vita hardware remain outside the verified scope.
