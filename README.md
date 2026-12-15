# Stunt Track Driver · Portable C

A reconstruction of the English PC game with a shared C11 engine for Linux, WebAssembly and PlayStation Vita. This repository contains the portable source, Vita launcher artwork, replay inputs and validation reports. The original game data, saves, compiled releases and separate Windows matching project are excluded.

## Play on PS Vita

**[PS Vita installation guide](source/vita/README.md#install)** — Build the VPK or use an existing one, prepare your game data, and transfer both over USB or FTP with VitaShell.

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

The [validation guide](source/portable/validation/README.md) describes comparisons against the original and their limits. The [coverage table](source/portable/validation/coverage.tsv) maps 791 entries to C models. Coverage alone does not establish identical behavior on every path. The targets tested are little-endian with IEEE floating point.

The [engine guide](source/portable/README.md) describes the original distribution layout and lower-level build commands. Use the paths above for this repository.
