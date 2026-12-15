# Frame driver

Run `python3 check.py /path/to/STUNT.EXE` with Unicorn and a C11 compiler.
The test compares 96 scripted runs of 0042974c with driver_run. It checks
return status, the mapped globals, track label, saved palette range and
21,737 service calls with selected arguments and state at each boundary.
Audio, JAM access, countdown, input, motion, crash handling, presentation
and timing are host services here. The cases include 665 motion updates,
custom tracks, failed opens and reads, pauses, negative events and awards.

The host supplies a null-terminated track name, DAT event codes, custom
piece bytes, frame metadata and palette entries 80 through 127. The
callback must supply a running clock and a terminating condition. Provide
valid indices and enough records for the final post-read increment.
The intro waits for a 33 ms deadline. Main play advances after the current
deadline has passed. The next deadline uses the interval before motion,
with an additional 2000 ms for event 17. The JAM read uses the old frame.
Input and motion see the incremented frame, including on a failed read.

## Camera and viewport

The three camera routines have independent entry points. Camera state
persists across frames. Initialize it to zero and provide the active
sprite banks, model handles and render callback. Use ordinary game
coordinates, nonnegative speeds and elapsed times, valid current DAT
rows and valid sprite indices. Sprite handles are 32-bit opaque values.
The active HUD bank must include index 65 for the fastest bar animation.

- `camera_height` (00418e8c) advances the wobble clock, updates the
  vertical bias or distance target and returns the displacement used
  by the shadow. Launch mode inhibits distance smoothing. The reduced
  resolution mode multiplies depth by 1.8 before truncating it.
- `camera_frame` (0041929c) includes that height step. It sets the
  unscaled trail height, places the model and shadow, applies crash
  offsets, dispatches effects and shading, and selects the cursor and
  instrument sprites. Timed play updates the remaining milliseconds.
  The callback receives the camera, service address, handle, x and y.
  Sprite calls use mask 15 on the active page. Shade calls use x for
  the signed shade value. The remaining calls use the camera and host
  state. The checker intercepts renderer calls and compares their order,
  arguments and camera fields. It does not render the 3D models.
- `camera_viewport` (0041a0cc) copies indexed pixels from disjoint JAM
  and page buffers. It returns the number of source rows consumed.
  Normal 640×480 output doubles 320 source pixels in each direction.
  The 188-wide path doubles horizontally. The other low-resolution path
  copies the requested row width directly. Both single-height paths
  include row 240 when storage permits. The C version stops at the last
  complete row for shorter buffers, rejects invalid copy spans and
  clamps negative horizontal offsets for undersized sources.

The existing `car_camera` entry point still provides only crop and model
coordinates for the desktop and Vita adapters. Those callers own crash
placement and HUD drawing. Calling both entry points for one frame would
advance the camera twice.

The driver checker also covers 512 adapter projections, 512 independent
height comparisons and 512 complete camera frame calls, including 5,418
renderer events. All 30 viewport comparisons check the entire destination
against x86. Another 60 short-buffer cases check the C bounds behavior.
