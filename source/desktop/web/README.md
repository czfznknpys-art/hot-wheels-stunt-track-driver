# Web version

This server runs the same native game library as the Vita app. It serves one player at a time. A new connection takes over from the previous tab. Use a private network or the owner-only cloud preview. Keep the server running during play.

From the kit root on Linux with Python 3.12, make and a C compiler, prepare a separate STUNT folder according to source/vita/README.md. Then run

    python3 -m pip install aiohttp Pillow
    HOST=127.0.0.1 python3 source/desktop/server.py STUNT

Open http://127.0.0.1:3000/ on that computer. For a managed cloud preview set HOST=0.0.0.0. The server compiles the library into a temporary directory. All saves go under STUNT/SAVES on the server. Keep the folder when upgrading. Old Quick Race session times were in memory only.

Tap the intro to start audio and skip to the title. Tap the trophy for Grand Prix, the construction track for the garage, or the flags for practice. Tap a course or garage slot. In the garage, tap a shelf piece then Add. The bottom row also supports Undo, Back, and Save / Race. Tap an unlocked car on the wheel and the green arrow to race.

Rotate to landscape for the largest touch controls. Use left and right, gas and brake, the roll buttons, and front or back flip in the air. Flip buttons use the original pitch controls. Pause via the pause button. Tapping a pause menu entry confirms it. Leaving the tab pauses driving.

On a keyboard use arrows to navigate, Enter to choose, Escape to go back, and Space to save in the garage. Z undoes a piece. Use arrows for steering, acceleration and braking, Z and X to roll, P to pause or resume, R to restart and M to mute. Release gas on takeoff before pitching with up or down.

Browser integration was exercised with Chromium touch emulation at 390×844 and 844×390. The server sends JPEG frames and 48 kHz stereo over one WebSocket. Latency depends on the network. This test did not use physical iPhone Safari.

## Race finishes

After a successful preset race, tap to skip the course ending or let it play. Results animate the crashes, tricks and medal. Tap again to continue. Custom races go straight to results. The finish time is recorded before playback. Animation runs at 30 Hz with approximate car tumble depth and a separate random seed for celebration particles.
