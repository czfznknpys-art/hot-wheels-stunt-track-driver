# Stunt Track Driver for Vita

This is a playable engineering candidate for the English Windows disc. The original dashboard uses MENU.ASP for the segmented timer, speed bar and logo animation. Practice counts up and Grand Prix counts down. Results display whole seconds.

The native Vita app uses the recovered C game logic, software rendering, disc artwork and movies. STNT00001 is a local test ID. The VPK contains the application and LiveArea files only. No firmware, Sony modules, PC executable or retail game data are bundled.

## Install

1. Back up any previous ux0/data/STUNT directory, especially SAVES. Keep unrelated titles with the same test ID separate.
2. On a computer with Python 3.12, run these commands from the extracted kit root. Use the English ISO or its ZIP and a destination that does not exist yet.

       python3 -m pip install pycdlib==1.23.0
       python3 source/vita/prepare.py "/path/to/disc.iso" STUNT

3. Copy the resulting STUNT directory to ux0:data/STUNT on a Vita or ux0/data/STUNT inside Vita3K storage. Keep uppercase DATA, MENUDATA and SAVES directly inside STUNT. Allow about 466 MiB. The tool verifies STUNT.EXE, extracts 244 files, builds MENUDATA/GARAGE.BIN and generates SHA256SUMS.
4. Install STUNT.vpk through Vita3K or VitaShell and launch Stunt Track Driver. The app uses the Vita display and audio services directly. It needs no extra plugins.

Profiles alternate between SAVES/PROFILE0.VIT and PROFILE1.VIT. They preserve best times, car unlocks and course availability. Custom courses use TRACK0.VIT through TRACK3.VIT. The original DAT defaults remain intact. Back up the whole SAVES directory when upgrading. A Grand Prix starts at stage one each time.

## Controls

* D-pad or stick navigates menus. Cross confirms and Circle goes back. Cross can skip intro and win movies.
* Choose Practice, Grand Prix, Build a Track, Credits or Exit. Triangle on the course screen selects Wire once Basement is available.
* Steer with Left and Right or the horizontal stick. Cross or Up accelerates. Square or Down brakes. Release the accelerator after takeoff, then use Up or Down for pitch. L and R roll. Start pauses for resume, restart or quit to title.
* In the garage, Left and Right change piece, Up and Down move by four, Cross adds and Square undoes. Start saves and continues to car selection. Circle returns to the slots.

## Rebuild

From the kit root with a hard-float Linux VitaSDK on PATH and VITASDK set, run the following. The tested SDK and Vita3K hashes are in source/vita/evidence/builds.txt.

    make -C source/vita -j4 OUT=/tmp/stunt-vita package
    python3 -m pip install unicorn
    make -C source/vita OUT=/tmp/stunt-vita DATA="$PWD/STUNT" host compare

The package target writes /tmp/stunt-vita/STUNT.vpk and checks its six allowed entries, title, images and SELF. The validator in tools is from Yannis100/vita-port-skill under its included MIT license.

## Verification and limits

Vita3K v0.2.1 build 4577-7f4ef0a4 installed the VPK in a clean app directory. The installed build was driven with controller events through the title, Grand Prix, car screen, countdown, driving, pause, resume, garage edit, save, custom race and result. See STUNT-Vita3K-Play.png.

Separate test executables link the same game library and feed input to app_tick. They render frames in memory and drain the audio mixer. The included input masks win all six timed stages using model 1 then model 12. The tests check times, victory, profile reload, restart, credits, four garage slots and a custom finish. Extended tests cover the entire intro, timeout, retry, course availability, Wire finish and Exit. The extended log counts 194 full-scale samples across the run. The host test covers all twelve cars. The ARM comparison checks sampled RGB images and state against the host on seven courses.

To reproduce the replay, use an isolated emulator storage directory with fresh prepared data. Copy source/vita/tests/stage*.bin into its STUNT data folder. Build with make -C source/vita replay and use /tmp/stunt-vita/replay.self as eboot.bin in a disposable copy of the installed app. Read ux0/data/STUNT/REPLAY.TXT after exit. Preserve that log and the unlocked profile, then use make -C source/vita extended and repeat with the new replay.self. Restore the normal eboot.bin afterward. Never run these tests against personal saves.

This build adapts the PC menu labels, input, HUD, audio mixing and file handling for Vita. The LiveArea artwork is original to this package. The separate recovery study maps 791 entries in whole or part and identifies 73 Windows import jumps. This port uses a subset. No Watcom byte-match claim is made. The campaigns tested here establish playable paths, not exhaustive equivalence of every PC routine, stunt, unlock, sound or custom layout. Physical Vita memory use, performance, suspend and resume remain unverified.

## Race finishes

Successful preset races play their course endings (650 JAM frames across seven courses). Cross or Circle skips to results. The game records the time once before playback. Medals follow the course leaderboard, including gold on a first-place tie. A timeout earns no medal. Unplaced runs with at least six crashes show the truck. The animated tally groups crashes in fives and tricks in tens. Scores of 50 tricks or more trigger the celebration.

Finish sequences use the recovered camera transforms and model depth. The playback clock follows the race interval, waits 31 ms for the first impact frame and then advances every 26 ms. The 60 Hz presentation loop gives each impact frame at least one display interval. Repeated race frames reuse the last pose so the camera stays in sync with motion. Sound selection and celebration particles share a single Watcom random stream seeded from the platform millisecond clock. Controlled tests use fixed seeds. Live runs can differ with startup timing. The replay logs in evidence cover gameplay. The four results cases in tests/results.c use controlled scores on a test profile.

For isolated medal tests, use make -C source/vita results in place of replay. Run the resulting replay.self with disposable data as above. RESULTS.TXT contains the two sampled celebration hashes and the gold, silver, bronze and unplaced cases. This log matched on Vita3K, Linux and WebAssembly with seed 1.
