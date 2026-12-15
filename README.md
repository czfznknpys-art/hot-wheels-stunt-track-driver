# Hot Wheels: Stunt Track Driver

I wanted to play the original PC game on a PS Vita. That meant figuring out how the English version of `STUNT.EXE` worked, from the way the game plays its track videos to how it counts your crashes at the end of a race. The result is a C port that also runs on Linux and in a browser.

**[Install on PS Vita](source/vita/README.md#install)**

You'll need a homebrew-enabled Vita with VitaShell and a copy of the English PC game. The VPK installs the app. The tracks, movies and sounds come from your disc. The guide walks you through building the VPK, getting the files off the disc and copying everything over USB or FTP.

If you already have `STUNT.vpk` and a prepared `STUNT` folder, [skip straight to the transfer instructions](source/vita/README.md#transfer-with-vitashell).

## Build the game

The GitHub ZIP contains the source code. You'll need to build the version you want and supply your own game data.

On a Mac? [Jump to the macOS instructions](#build-on-macos).

On Linux, install GNU Make and a C11 compiler, then run the command for your platform from the root of this repo.

| Platform | What else you'll need | Command | Where to find the build |
| --- | --- | --- | --- |
| PS Vita | VitaSDK with `VITASDK` set and Python 3 | `make vita` | `build/vita/STUNT.vpk` |
| Linux | SDL2 development headers and pkg-config | `make sdl` | `build/stunt` |
| Browser | Emscripten and Node.js | `make browser` | `build/browser/` |

### Build on macOS

You can use the same SDL2 target as the Linux build to compile a native Mac executable. I haven't tested this on a Mac yet.

Open Terminal and run `xcode-select --install` if you don't already have Apple's Command Line Tools. Once the installer finishes, install [Homebrew](https://brew.sh/) if you need it, then grab the build tools.

```sh
brew install make pkgconf sdl2 python
```

If you've already downloaded the source, open the repo folder in Terminal and skip the first two commands below. Keep the project in a path without spaces so Make can find the files.

```sh
git clone https://github.com/czfznknpys-art/hot-wheels-stunt-track-driver.git
cd hot-wheels-stunt-track-driver
gmake -j4 sdl CC=clang
```

Homebrew calls GNU Make `gmake`. Run that last command again whenever you change the C code. It builds `build/stunt`, which you launch from Terminal.

If the build can't find `SDL.h`, point `pkg-config` at Homebrew's SDL2 installation and try again.

```sh
export PKG_CONFIG_PATH="$(brew --prefix sdl2)/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
gmake -j4 sdl CC=clang
```

Once you've [prepared the game data](#get-the-files-from-your-disc), run `./build/stunt "$PWD/STUNT"` from the repo root.

### Get the files from your disc

All three versions use the same `STUNT` folder. If yours already contains `DATA`, `MENUDATA` and `SAVES`, you can skip this step. Back up your saves before replacing an existing folder.

To start fresh, replace `/path/to/disc.iso` with the path to your English disc image and run these commands from the repo root.

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r source/requirements.txt
python3 source/vita/prepare.py "/path/to/disc.iso" STUNT
```

### Start playing

**On Vita**, copy the folder to `ux0:data/STUNT` and [install the VPK with VitaShell](source/vita/README.md#transfer-with-vitashell).

**On Linux or macOS**, run `./build/stunt "$PWD/STUNT"`. You can find the [controls here](source/portable/sdl/README.md).

**In a browser**, start a local server with Python.

```sh
python3 -m http.server 8088 --bind 127.0.0.1 --directory build/browser
```

Open [localhost:8088](http://localhost:8088) and choose your `STUNT` folder when prompted.

## Decompilation

There were two big questions along the way. Could I rebuild the exact Windows executable from the disc? And once I understood the code, could I get it running on a Vita without Windows?

The first part worked. A separate Windows build matched all 501,248 bytes of the original English `STUNT.EXE`. Getting there took two compilers, custom compiler settings and some assembly to put everything back where the original game expected it.

This repo is home to the second part. The portable code uses each platform's own services for things like sound and input. You can play without `STUNT.EXE`.

If you're curious about the code, try following one function through the project. Look up `00410011` in the [Windows matches](docs/windows-matches.tsv) to see its byte range and hash. Find the same address in the [portable C table](source/portable/validation/coverage.tsv) and you'll land on `decode` in [jam.c](source/jam.c). That's where the game unpacks compressed video from the disc.

<details>
<summary>What's covered by the byte-for-byte match?</summary>

The [inventory](source/functions.tsv) lists 791 game and runtime routines plus 73 jumps to Windows services. The Windows build used Watcom for 740 routines and GCC for 51, matching 169,949 bytes of instructions. It relied on the original addresses and calling conventions, with assembly for imports and layout. Paths in the Windows matches table refer to that separate project.

The original and rebuilt English executables share this SHA-256 hash.

```text
a938949d705e2e06af80c22bdd76b10b52df811342e5a5b28bc23ba716903850
```

The portable C table accounts for all 791 routine addresses. Some share an implementation, and a few runtime routines only run in isolated tests. The function names and types are best estimates from reverse engineering.

</details>

## How close is the port?

I checked the portable code against the [original disc version](source/portable/validation/disc.txt), then used recorded inputs to play through the same races on different platforms. The [Vita3K campaign](source/portable/validation/vita-campaign.txt) produced the same replay log and all six save files as the Linux and browser builds.

Sound was a little trickier. The game uses the clock to pick a starting point for its random numbers. Even with identical inputs, reopening the game could change the sounds you heard. The replay test now resets that starting point every time it opens the game. When you play, the game still uses the clock.

Those checks cover the races and inputs in the tests. I haven't verified the port on a physical Vita, and some floating-point edge cases and Windows exception handling remain untested.

### Run the checks yourself

You can build the core libraries and replay tools without a disc. This is also what CI builds.

```sh
make -j4 core models replay
```

To compare Linux and WebAssembly replays, you'll need Emscripten, Node.js and a prepared `STUNT` folder. **Use a copy of your saves** so the tests don't overwrite your progress.

```sh
make replay wasm-replay
python3 source/portable/compare.py STUNT build
```

The [validation guide](source/portable/validation/README.md) covers the rest of the tests and how to repeat them.
