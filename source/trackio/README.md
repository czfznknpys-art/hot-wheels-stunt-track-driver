# Startup, effects and action bindings

Run `PYTHONPATH=/tmp/isomod python3 source/trackio/check.py /tmp/STUNT.EXE`. The check builds a temporary C11 shared library and compares it with isolated Watcom x86 routines. It does not start the game. The tests substitute startup services, the clock, sprite rendering, audio, wall preparation and runtime memset. They use the original scene instance functions on the x86 side and the existing portable models module on the C side. Only the test harness uses the addresses in STUNT.EXE.

The application supplies the two trail displacement tables and sprite handles. Coordinates in the race module's particle arrays remain in their original units. Asset pointers become model slots in the scene. The single action_input callback slot allows all bound device keys to switch into recording together. Set its devices and ticks fields before use. As in the device layer, callers provide valid key and action IDs and retain recording storage until recording ends.

The map lists behavioral comparisons. The effects checks include eight signed boundary cases for negative fixed-point coordinates and wrapping frame and position updates. The portable module runs independently of the exact Windows reconstruction.
