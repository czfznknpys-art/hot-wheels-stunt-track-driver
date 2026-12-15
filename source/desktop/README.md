# Stunt Driver · Quick Race

The desktop host uses the recovered C modules and the original English disc. It supports seven courses and twelve cars. It reads the disc and keeps best times in memory for the current session. The disc image and Windows executable are not distributed in this package.

## Linux x86-64 build

Extract the desktop ZIP, then place your English ISO beside StuntDriver. The original Hot-Wheels ZIP with the file “Hot Wheels - Stunt Track Driver.iso” inside also works. Launch from a terminal in that directory.

    chmod +x StuntDriver
    ./StuntDriver

To keep the disc elsewhere, pass its path.

    ./StuntDriver "/path/to/Hot Wheels - Stunt Track Driver.iso"

This Linux executable was built on Debian 13 with PyInstaller 6.22.3. It needs a compatible glibc, a graphical session and a temporary directory from which shared libraries can load. For other Linux systems, use the source instructions below. For a noninteractive startup test, append --test to the command. This injects keyboard events into SDL, checks motion and exits.

## Controls

- Left and right select a track. Up and down select a car. Enter starts.
- Hold up to accelerate. Down brakes. Steer with left and right. WASD also works.
- On a jump, release the throttle before using up or down to pitch. Z and X roll.
- P pauses. R restarts. Esc returns to the selector. M toggles sound.
- F11 toggles native fullscreen. The browser includes a Full screen button.

## Source setup

From source/desktop on Linux with Python 3.12 and a C11 compiler installed, run the following.

    python3 -m venv .venv
    .venv/bin/python -m pip install pygame-ce==2.5.8 pycdlib==1.23.0
    .venv/bin/python drive.py "/path/to/disc.iso"

The source launcher compiles the game modules into a temporary shared library. An optional single-player web frontend streams frames and stereo audio and relays input. It requires a prepared STUNT folder, an access-controlled network and a WebSocket-capable browser. It has no separate authentication. A new connection takes over the active game. The hosted preview uses the cloud workspace's private preview access.

    .venv/bin/python -m pip install aiohttp Pillow
    .venv/bin/python ../web/server.py /path/to/STUNT

## Scope

Quick Race has new menus, HUD, controls and a real-time host loop. The C simulation handles steering, contacts, stunts, jumps, engine updates, impacts and timing. The background comes from JAM, track records from DAT, car geometry from MMD and BMP, and audio from SIG and TID. The camera uses the recovered gameplay projection with host choices for car scale, perspective, shadow, angle and clipping. The host uses the full JAM palette. It advances one record per tick, runs a crash animation before respawning, and ends at the finish marker. The replay tests use their own deterministic timing and scripted services.

The original championship, editor, unlocks, Windows device interfaces and complete effects are outside this build. Visual timing, crash recovery, sound variation and driving feel still require comparison to a live Windows run. The browser can add network latency. There is no Vita package.
