# Indexed surface presentation

Compile `display.c` alongside `../video.c`. A headless caller can pass a packed frame to `display_frame` and feed its indexed output to `display_rgb`. The latter applies a 768-byte RGB palette and writes tightly packed RGB888 pixels. It emulates the effect of the hardware palette for a host with no indexed display. The caller owns all buffers and must provide disjoint storage.

For example, a 320 by 240 input can be presented in the game's 320 by 200 fallback mode. Here `source` holds 76,800 palette indices and `palette` holds 256 RGB triples.

```c
uint8_t indexed[200][320];
uint8_t packed[200][320][3];
if (display_frame(source, 320, 240, 200, &indexed[0][0], 320))
    display_rgb(&indexed[0][0], 320, 200, 320, palette, &packed[0][0][0]);
```

## Presentation rules

The x86 globals at `005b447c`, `005b4480`, `005b4484` and `005b44a0` supply the source height, width, output height and source pointer. A zero at `00480328` suppresses presentation. A 480-line target uses the front surface. All other modes restore and lock the back surface, copy rows, unlock, and flip the front surface. Restore or lock failure aborts the copy. Unlock and flip results are ignored. `display_present` returns whether a copy happened. The original routine uses side effects. The host owns lock storage, device lifetime and vertical synchronization.

The 240-to-200 fallback copies the first four rows of each five-row group and includes the fifth in groups 6, 12, 18, 24, 30, 36 and 42, numbered from zero. It ends with row 239. The original x86 copies only complete four-byte words in this path. The other paths preserve all bytes up to the specified width. Pitch padding remains untouched. Clearing uses the output height, leaving the final 40 source rows intact in fallback mode.

## Verification

Run `python3 check.py /path/to/STUNT.EXE` with Unicorn and a C11 compiler. The tests compare 216 complete surface buffers and simulated DirectDraw call sequences, 36 source clears and two vertical blank calls against x86. They also compare 36 software RGB conversions against a separate palette lookup over the original indexed buffers. Tests cover inactive display, restore and lock failures, ignored unlock and flip failures, odd widths, pitched buffers, and the 320 and 640 pixel modes. DirectDraw hardware, timing, and the host's windowing system are outside this test.
