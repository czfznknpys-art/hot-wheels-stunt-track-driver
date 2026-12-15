# Native SDL2 desktop build

This frontend uses the same C game state, renderer and stereo mixer as the handheld build. It runs with SDL2 and a prepared game directory. The directory must contain DATA, MENUDATA and writable SAVES. Profiles use the same files as the Vita build. Use a separate copy of SAVES if you want to keep the platforms independent.

From the source directory on Linux, install a C11 compiler, make, pkg-config and SDL2 development headers (libsdl2-dev on Debian). Build and run with

    make -f portable/Makefile sdl
    /tmp/stunt-portable/stunt /path/to/STUNT

The path defaults to the current directory. No Python interpreter, web server, Windows executable or CPU emulator is required for gameplay. If the audio device cannot open, the game reports the error on stderr and continues silently.

## Keyboard

| Action | Key |
| --- | --- |
| Browse menus or garage | Arrow keys or WASD |
| Select, skip movie or add piece | Enter |
| Back | Escape |
| Accelerate or brake | Up or Down, W or S |
| Steer | Left or Right, A or D |
| Roll in air | Z or X, Q or E |
| Pause or resume | P, Space or Escape |
| Undo garage piece | Backspace or Delete |
| Save garage track and choose car | P or Space |
| Secondary track selection | T |

The SDL window presents the 720 × 540 play area without the Vita screen borders. The game presents driving, finish sequences and results at 60 Hz and other pages at 30 Hz. Audio remains at 48 kHz. The Mac and Windows targets also support mouse navigation and driving. Hold left to accelerate, move left or right to steer, and hold right to brake. Middle-click pauses.

## Headless check

The test build replays stage one using real SDL keyboard events, the dummy SDL video and audio drivers and the regular game loop. It skips frame pacing for the test. Run the shell wrapper so that save writes go to a disposable profile. Use a prepared directory with the original DAT records.

    cc -std=c11 -O2 -DSTUNT_SDL_TEST $(pkg-config --cflags sdl2) \
       portable/sdl/main.c /tmp/stunt-portable/libstunt.a \
       $(pkg-config --libs sdl2) -lm -o /tmp/stunt-portable/sdl-test
    sh portable/sdl/smoke.sh /tmp/stunt-portable/sdl-test /path/to/STUNT

The expected result is a silver medal in 66,707 milliseconds after 1,973 race inputs and 215 outro frames. The check also requires pause and resume, nonzero audio samples and successful save handling. The dummy driver cannot establish physical audio latency or speaker fidelity.
