# Scene activation

`activate_scene(SceneState *s, int32_t index)` handles the object index produced by immediate controls or the delayed main-loop action. It reads command and destination from offsets 72 and 76 of the 88-byte object record. The action field at offset 84 gates selection. The scene and item arrays are host projections and must point to the live state, including objects on pages 1 and 4. Commands assume valid asset indices, at most 256 editor entries, and one-based progress through the six championship stages.

| Command | Behavior |
|---|---|
| 1, 67 | Enter destination and remember the current page. Command 1 resets the timer first. |
| 2 | Update selection, redraw and change music if needed. |
| 3 | Remove a piece when the editor contains one. |
| 4 | Enter destination, save track text and clear editor state. |
| 5 | Select a slot. |
| 66 | Return to the remembered page. |
| 100 | Run a single race and store a successful time. Custom tracks launch with ID zero and rank at slot plus eight. |
| 101 | Run the current championship stage. Success records the result, unlocks a track if needed and advances progress. Failure resets results and progress. |
| 102 | Prepare a nonempty custom course, save and clear the editor, switch page and set custom mode. |
| 103 | Request exit. |

All others leave state alone. On page changes the routine calls SCENE_ENTER with the activating object index, clears the input latches, sets the page counter to -10, dispatches a frame, sets the current page counter to -10 again, applies its palette and presents.

The synchronous host callback accepts three payload words. SCENE_SOUND takes sound ID and variant. SCENE_RACE receives the track ID and must populate race outcome fields before returning. SCENE_RANK receives track ID and seconds and updates the 480-byte time table. SCENE_PALETTE, SCENE_MUSIC and SCENE_FREE receive the palette, track and allocation IDs respectively. SCENE_BACKGROUND reads the current page dimensions, source and destination from state. Other drawing and editor calls access shared state via the host context. SCENE_OPEN receives borrowed path and mode strings and returns an opaque stream, zero on failure. SCENE_WRITE receives a borrowed byte span as pointer, length, stream. SCENE_CLOSE receives a stream and must tolerate zero for failed editor opens. Use little-endian binary save fields and Windows text mode for editor rows.

Run `python check.py /path/to/STUNT.EXE` with a C11 compiler and Unicorn. The 576 comparisons cover 18 command values and 32 initial state combinations. The harness checks callback order, state and outgoing file bytes with host operations replaced. It deliberately changes the counter on dispatch to check the second reset. The transition comparison replaces the page loader, which is tested separately below. Race simulation, editor helpers, actual filesystem writes and rendering remain outside this test.

## Page loader

Route SCENE_ENTER to `enter_scene(s, loader)` for the new active page. Supply its kind, persistent asset handles and a directory including the trailing separator. The original stores started in scene offset 44 and last_tick at 005f9bfc. Share the flags and tick fields with the main loop and menu dispatcher. The game has six championship stages. Preserve this limit because storage after the six time records is reused for wheel rendering. The seventh availability word at 005fa12c also serves as wheel phase.

The loader resets input-related flags, restores controls, initializes per-page timers, loads garage resources on demand and reads the selected track in the editor. Wheel scenes set position and rotation, initialize rendering, select music when needed and arm the unlock sound. The unknown page path still performs common resets and clock sampling.

SCENE_TICKS returns milliseconds. SCENE_ALF and SCENE_ASP receive a borrowed path, with SCENE_ASP returning an asset ID or zero. SCENE_ERROR receives title and detail strings. SCENE_READ receives a writable character buffer, capacity and stream, returning nonzero on a successful line. SCENE_APPEND receives the parsed piece ID. SCENE_POSITION receives an object and three floats by borrowed pointer. SCENE_ANGLE takes object, rotation and phase. SCENE_PARAM_A through C each receive the model ID and return values passed to SCENE_APPLY in C, B, A order. The active page supplies its palette. SCENE_VIEW takes framebuffer, width and height.

The same test script compares 288 loader scenarios to 0041ede4 with direct callees stubbed. It checks call sequences and selected arguments, cached and failed assets, editor reads, unlock-dependent frame changes, counters and timer state. This does not verify the implementations of the file, asset, audio or drawing services.
