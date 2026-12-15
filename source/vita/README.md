# Stunt Track Driver for PS Vita

## Install

**Do I need the ISO on my Vita?** No. You only use the English PC disc image once, on your computer, to make a folder called `STUNT`. The Vita reads that folder directly. If you already have a prepared folder with `DATA`, `MENUDATA/GARAGE.BIN` and `SAVES`, [skip the extraction](#transfer-with-vitashell).

You'll need a homebrew-enabled Vita with VitaShell, at least 500 MiB free on `ux0:`, and a computer. The **VPK** installs the app. The **STUNT folder** supplies the game files. You need both.

**Updating an existing install?** Back up `ux0:data/STUNT/SAVES`, then install the new VPK over the old one. Keep your existing game folder.

### Get the VPK

Open the [Vita release](https://github.com/czfznknpys-art/hot-wheels-stunt-track-driver/releases/tag/vita-v0.0.10-alpha). Under **Assets**, download **[STUNT-v0.0.10-alpha.vpk](https://github.com/czfznknpys-art/hot-wheels-stunt-track-driver/releases/download/vita-v0.0.10-alpha/STUNT-v0.0.10-alpha.vpk)**. You can leave the filename as it is. The `.sha256` file is an optional checksum.

<details>
<summary>Prefer to build your own VPK?</summary>

On Linux, install VitaSDK, GNU Make and Python 3. Set `VITASDK` to the SDK directory and run `make vita` in the repo root. The installer will be at `build/vita/STUNT.vpk`.

</details>

### Prepare your game data

1. Use the **1998 English Windows CD-ROM**. You can Google `Hot Wheels Stunt Track Driver 1998 English PC ISO` to identify the right edition. Use a disc image you own or have permission to use. This repository doesn't host the ISO or the original game data.
2. Download the [source ZIP](https://github.com/czfznknpys-art/hot-wheels-stunt-track-driver/archive/refs/heads/main.zip) and extract it. Open the folder containing `README.md` and `source`.
3. Put a copy of your disc image in that folder and name it `disc.iso`. A ZIP containing exactly one ISO also works. In that case, use `disc.zip` instead of `disc.iso` in the commands below.
4. Install [Python 3.12](https://www.python.org/downloads/) and open a terminal in that folder. Allow about 1.5 GB of free space on your computer for extraction.

**Windows PowerShell**

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install pycdlib==1.23.0
.\.venv\Scripts\python.exe source/vita/prepare.py disc.iso STUNT
```

**macOS or Linux Terminal**

```sh
python3 -m venv .venv
.venv/bin/python -m pip install pycdlib==1.23.0
.venv/bin/python source/vita/prepare.py disc.iso STUNT
```

Look for **245 files extracted** and a new `STUNT` folder. The script checks the English executable and refuses to overwrite existing folders. If you see `Unexpected STUNT.EXE version`, check your disc edition. If `STUNT` already exists, move it somewhere safe before trying again.

### Transfer with VitaShell

1. **Back up any existing `ux0:data/STUNT/` folder** to your computer, especially `SAVES`. Check that title ID `STNT00001` is not in use by another app.
2. Open VitaShell. Press **START** and set **SELECT button** to **USB** or **FTP**. Close settings and press **SELECT** to connect.
   - **USB** — Connect the cable. Use the storage device mounted as `ux0:`. Its root appears on your computer as a drive. Open or create the `data` folder there.
   - **FTP** — Connect both devices to the same trusted Wi-Fi network. Enter the address and port shown by VitaShell in your FTP client and open `ux0:/data/`.
3. Copy the whole `STUNT` folder into `data`. Copy the VPK separately to the root of `ux0:`. If upgrading only the app, keep your existing prepared data and saves.
4. Wait for transfers to finish. Eject the USB drive or disconnect the FTP client, then close the connection in VitaShell.

Check the layout in VitaShell before installing.

```text
ux0:/
├── STUNT-v0.0.10-alpha.vpk
└── data/
    └── STUNT/
        ├── DATA/
        ├── MENUDATA/
        │   └── GARAGE.BIN
        └── SAVES/
```

### Install and launch

1. In VitaShell, open `ux0:`, select your `.vpk` file and press the confirm button. Accept the installation prompt.
2. Return to the home screen, open **Stunt Track Driver** and select **Start**.
3. Press **Cross** to skip the intro. Choose **Practice**, then select a course and car to check the installation.

### Troubleshooting

- **CHECK UX0:DATA/STUNT** — Check that the folders are uppercase and directly inside `ux0:data/STUNT/`. A common mistake is copying the folder twice, creating `STUNT/STUNT/`.
- **Missing garage data** — Prepare the folder again from the disc image and check for `MENUDATA/GARAGE.BIN` before copying.
- **Using Vita3K** — Install the VPK through the emulator and put the prepared folder in `ux0/data/STUNT/` under its configured storage directory. The [replay tests](../portable/validation/README.md) ran in Vita3K. Physical hardware remains unverified.

### Saves and updates

Profiles alternate between SAVES/PROFILE0.VIT and PROFILE1.VIT. They preserve best times, car unlocks and course availability. Custom courses use TRACK0.VIT through TRACK3.VIT. The original DAT defaults remain intact. Back up the whole SAVES directory when upgrading. A Grand Prix starts at stage one each time.

## Controls

* D-pad or stick navigates menus. Cross confirms and Circle goes back. Cross can skip intro and win movies.
* Choose Practice, Grand Prix, Build a Track, Credits or Exit. Triangle on the course screen selects Wire once Basement is available.
* With Air Touch enabled, flick the car on the front screen or swipe the rear pad during a jump. Swipe vertically for pitch or horizontally for roll. Faster flicks spin the car faster and coast longer. Drag to set the angle directly. Hold still to stop turning. Lift to coast, then touch again to catch the spin. Landing still depends on the angle of the car.
* With Air Stick enabled, either stick controls pitch vertically. The right stick also rolls the car horizontally. Push farther for faster rotation. The left stick still steers horizontally.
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

## Local trophies

Tap Trophies or press Square at the title screen to view trophies and per-track gold medals.
Tap the screen or press Circle to return. In Practice, press Triangle to select Wire once
Basement is unlocked.

| Grade | Trophy | Goal |
| --- | --- | --- |
| Bronze | First Gear | Finish a standard race successfully |
| Bronze | Airborne | Record a stunt |
| Silver | Stunt Master | Record 50 stunts across successful races |
| Gold | Track Champion | Finish the six main courses successfully |
| Gold | Gold Rush | Earn a gold medal on each of the six main courses and Wire |
| Platinum | Off the Grid | Unlock Wire, independently of other trophies |

Practice and Grand Prix count. Custom courses do not. Existing Wire access
earns Platinum on load. The original profile has no per-track medal history,
so other progress starts with this build. The game alternates between
`SAVES/TROPHY0.VIT` and `SAVES/TROPHY1.VIT` locally. These trophies do not sync
to PSN. Back up both files with your game saves.

## Settings and controls

Press Start for Settings or Select for Controls, including during a race.
Switch tabs with Start and Select or L and R. Cross saves and Circle cancels.
The intro fills 960 × 544 in both display modes. The display setting applies
again when the title screen appears.

Hold L and press Start to pause or resume a race, or to save and race in the
track editor. The top-center pause area and editor action bar still work.
