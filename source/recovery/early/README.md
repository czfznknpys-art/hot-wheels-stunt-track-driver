# Early game code

Run from this directory with Unicorn installed.

    python3 check.py /path/to/STUNT.EXE /path/to/DATA

The test compiles early.c with models, raster, assets and mathlib, and compares 1,283 cases against the English executable. The disc tests independently check JAM header allocation and TID group indexing. The supplied disc yielded 10 JAM files, 21 banks and 261 sample entries. The tests do not cover the remaining callbacks or screen transitions.

The input models use little-endian data and valid game dimensions. The caller provides enough storage for expanded pixels and the inclusive 241st low-resolution overlay row. Sequential JAM frame memory belongs to the caller. Host allocations replace 32-bit pointers, and file reads have added size checks. Display and sound callbacks model API boundaries. The ending loop expects an extra negative track marker, a working clock and callbacks for input, decoding and rendering.

Two single-instruction RET entries at 00410010 and 00414e84 are covered separately by ../abi/hooks.c.

## Frame rendering at 004180d4

The recovered dispatcher early_render owns the initial camera and reset paths, motion replay, frame caching, model positioning and animation rates, group-specific focal length, background and foreground scene projection, rasterization, JAM overlay, effects ordering and optional presentation. It uses the shared scene and trigonometry modules. The caller supplies valid scene object indices, a full 640 × 480 scratch buffer in both modes, raw packed geometry for camera bounds, decoded frame data with the required source rows and a RenderStage callback. The callback handles palette preparation, shade table generation, non-backdrop JAM copying, sparks, animation, dashboard and final presentation. SHADE_PALETTE uses the RGB palette with percent 100 and maximum 255. Model references use host bank indices. This recovery module remains separate from the live player.

The 66 new synthetic comparisons execute the original dispatcher with the seven callback targets intercepted. They check camera state, 10 instance records, screen geometry, focal restoration, render ticks, callback order and all 307,200 scratch bytes. The first 64 cases focus on camera deltas, bounds, cached frames and ordering with inactive model records. The last two project and rasterize a visible solid triangle at both resolutions. These cases do not test every game model or a complete race. Tests use the normal x87 control word 0x037f.

## DirectDraw mode changes at 0041450c

The recovered function early_mode issues separate driver creation, DirectDraw2 query, cooperative level, original or extended mode, surface creation and attachment requests. The low-height request uses one back buffer. Height 480 requests a primary surface only. The callback contract uses zero for successful HRESULTs. A repeated width and height returns immediately. Only a failed 240-line request enters the three further attempts. The DirectDraw2 calls request 8-bit color with zero refresh and flag 1. On a normal attachment failure the game continues. If the global mode height changes to 480 during that operation, it takes another reference to the front surface.

The 63 x86 comparison cases intercept COM, UI, error output, process exit and allocation services. They compare the entire request sequence, all 108 bytes of the surface descriptor, cleanup order, object references, memory requests, clips and dimensions. Cases include 320 × 200, 320 × 240, 640 × 240, 640 × 480 and 800 × 600. The final size is a branch test only. Every scratch allocation remains 307,200 bytes as in the executable. The attachment recheck is exercised by a synthetic callback mutation.

The model assumes valid DirectDraw objects and does not reproduce a guest null pointer fault. A null first object causes the cooperative-level error path. The termination notification substitutes for process exit. These are request-level comparisons without a physical display driver.
