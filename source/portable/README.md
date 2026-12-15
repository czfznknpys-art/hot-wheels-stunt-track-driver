# Stunt Track Driver • portable C edition
See source/portable/validation/README.md in the kit for the tested scope and verification commands. The browser, Linux and Vita applications share the portable engine. Original game data is distributed separately.

The shared library targets 60 Hz for driving, finish sequences and results on Linux with SDL2, on ARM with VitaSDK, and inside a browser with WebAssembly. All three use the same C source list in portable/sources.mk. The ports run without a Windows executable, an x86 instruction interpreter or the original assembly. The separate exact Windows reconstruction is unchanged.

## Game files

Extract STUNT-Game-Data.zip and keep the STUNT directory intact. It has DATA, MENUDATA and SAVES. Back up any existing progress first. The archive has fresh original records. To prepare the same files from your English disc instead, run these commands from the extracted source kit root with a new output path.

    python3 -m pip install pycdlib==1.23.0
    python3 source/vita/prepare.py "/path/to/disc.iso" STUNT

The preparation script checks the original executable and extracts editor descriptors. No executable is needed during play. Native platforms write to SAVES. The original DAT files remain unchanged.

## Play

- Browser • Serve the browser directory as static files over HTTPS or localhost. For local use, run the following command from the kit root, visit http://localhost:8088 and select the extracted STUNT folder. The browser reads files locally without uploading them. File selection is needed after reloading. Progress and edited tracks persist in IndexedDB under the site origin and the selected folder's name. Same-named folders share a browser profile on that site. Clearing site data removes it. Use a browser supporting directory selection, workers, IndexedDB and WebAssembly. Opening index.html directly with file URLs is unsupported.

      python3 -m http.server 8088 --bind 127.0.0.1 --directory browser

- Desktop • On x86-64 Linux with SDL2 installed, run the bundled executable. See source/portable/sdl/README.md for controls. The desktop uses the controller-style menu prompts.

      ./linux/stunt /path/to/STUNT

- Vita • Install STUNT.vpk and copy the prepared directory to ux0:data/STUNT. See source/vita/README.md. The title ID is STNT00001. Back up earlier files before replacing an installed version.

## Compile

Run from the source directory on Linux. The default output directory for the portable builds is /tmp/stunt-portable. The desktop needs SDL2 development headers and pkg-config. Web builds were tested with Emscripten 3.1.74 and Node. The handheld build requires VitaSDK in PATH and VITASDK set.

    make -f portable/Makefile -j4
    make -f portable/Makefile sdl
    make -f portable/Makefile browser
    make -C vita -j4 package

The browser target emits a self-contained static site in /tmp/stunt-portable/browser, separate from the game data. The optional original streaming server remains separate. The Vita package defaults to /tmp/stunt-vita/STUNT.vpk.

## Engine integration

Use portable/engine/app.h. Keep one App per process. Pass a stable, null-terminated data directory path to app_open for controller mode or app_start with touch enabled. Call app_tick with the held and newly pressed masks. After each successful call, read app_samples and call app_mix with capacity for 1,600 signed 16-bit stereo sample frames. Queue only the returned count at 48 kHz. Schedule the next update after 800 samples during active racing, outros and results, or 1,600 samples during launch, movies and menus. The caller supplies a 960 by 544 packed AABBGGRR scanout buffer, the mixer output, timing and controls. The active 720 by 540 image starts at (120,2). A zero tick return requests exit. Call app_close at shutdown. Resource caches use process-global state.

The platform must provide standard C files, writable saves, little-endian 32-bit integers, IEEE floating point and C11 support. The release builds use standard C11 arithmetic and disable fused floating-point contractions. No signed wrapping or aliasing overrides are required. The runtime presentation mode changes prompts and touch hit areas. The browser adapter mounts read-only asset files in a worker and stores a small writable save tree. No frame or sound streaming is needed.

## Test

From source, run the following with a prepared data path. The harness copies DAT files into temporary profiles, preserving the supplied saves.

    make -f portable/Makefile replay wasm-replay
    python3 portable/compare.py /path/to/STUNT /tmp/stunt-portable
    make -f portable/Makefile smoke DATA=/path/to/STUNT

The optional --vita argument to compare.py accepts the directory of a Vita3K replay containing REPLAY.TXT and SAVES. The recorded native, WebAssembly and Vita3K runs produced identical replay logs, two profile records and four track saves. See source/portable/evidence. Chromium and WebKit tests exercised touch menus, driving, pause and resume, garage save, page reload and a custom race. Earlier tests of the engine do not establish parity for every PC effect, timing edge or device.

Finish sequences use the recovered camera transforms and model depth. The playback clock follows the race interval, waits 31 ms for the first impact frame and then advances every 26 ms. The 60 Hz presentation loop gives each impact frame at least one display interval. Repeated race frames reuse the last pose so the camera stays in sync with motion. Sound selection and celebration particles share a single Watcom random stream seeded from the platform millisecond clock. Controlled tests use fixed seeds. Live runs can differ with startup timing.

From source, the following checks require Python with Unicorn and your original English executable. They cover 128 x86 transforms, all twelve cars at two depths, seven finish sequences with synthetic starting states and 1,479 particle frames with controlled clocks and seeds.

    python3 portable/tests/pose.py /path/to/STUNT.EXE /path/to/STUNT
    python3 portable/tests/particles.py /path/to/STUNT.EXE

The tests cover specific routines and playthroughs. They do not establish pixel or timing parity for the entire game. The user interface and platform services have been adapted. The separate Windows reconstruction is the byte-matching reference. Physical Vita and iPhone Safari remain untested. No native iOS application is included.
