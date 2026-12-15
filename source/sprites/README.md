# ASP sprite rendering

The three x86 routines share one C scanline loop in `asp_draw`. The caller passes a single frame and its length, a writable indexed destination, and a clip rectangle in destination coordinates. Pitch and inclusive left, right, top and bottom replace the globals at `005b4478` and `005b4490`. The return value reports success, including a fully clipped draw. The original callers use the framebuffer side effects.

| Address | Mode | Original stack arguments in order |
|---|---|---|
| 00410544 | ASP_NORMAL | x, y, opacity, frame, destination |
| 00410a98 | ASP_TINT | x, y, opacity, color, frame, destination |
| 00410dac | ASP_REPLACE | x, y, color, preserve, frame, destination |

## Decoding a frame

The file begins with a little-endian 32-bit slot count and that many 32-bit file offsets. The final 768 bytes hold the palette. Slots pointing to that palette have no frame data. The archive loader is handled separately in the assets module.

Each frame starts with five little-endian 32-bit values giving flags, signed x and y offsets, width and height. Add the offsets to the supplied coordinates. Next come `height` 32-bit row offsets relative to the frame. Each row consists of byte pairs giving the transparent skip distance and run length, followed by that many pixels. A zero run length ends the row. Each pixel holds a palette index and, when flag bit zero is set, a second byte with alpha in the range 0 through 15.

Normal mode copies non-alpha pixels directly at opacity 15 or higher. For blended draws the effective alpha is the integer quotient of opacity times source alpha divided by 15, with missing alpha treated as 15 and normal opacity capped at 15. The original table at `00480040` has a single exception. Opacity 12 and source alpha 14 yield 1. The 1 MiB ALF table at `004b4478` is indexed by effective alpha, source index and previous destination index, from high to low byte. Tint mode substitutes the requested color for the source index and always uses the table. Replacement mode copies the preserved index unchanged and substitutes the requested color everywhere else in each run.

## Verification

Run `python3 verify.py /path/to/game.iso` with a C11 compiler named `cc`, Python 3.9 or later, pycdlib and Unicorn. The script builds a temporary shared library, checks the executable hash, and compares entire 400 by 350 byte buffers against the original x86 routines. It uses the disc's GARAGE.ALF for 7,564 trials covering 969 frames in 58 archives, including 94 alpha frames. It skips 625 empty slots. Another 74 synthetic cases cover all opacity and source alpha pairs, offscreen rejection and single-pixel overlaps. All 7,638 comparisons passed.

The portable API rejects tint opacity above 15 and two-byte frames in replacement mode. It checks lengths while drawing, so a malformed visible row can leave earlier writes intact. The caller must supply a full ALF table when blending. Tests of malformed input cover only the C implementation. This module leaves surface allocation, palette selection and game integration to its caller.
