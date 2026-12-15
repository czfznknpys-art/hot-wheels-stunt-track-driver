# Frame dispatch

The recovered routine at `0041fc68` chooses a path by scene kind, which differs from the active scene index. The table at `0048680c` uses a 160-byte stride. Scene kind is at offset 4 and the unsigned counter is at offset 56. A callback can change the active scene before the final counter increment.

| Kind | Initial scene indices | Path |
|---|---|---|
| 0 | 0 | Basic menu |
| 1 | 5 | Congratulations |
| 2 | 8 | Three choices and hit testing |
| 3 | 6, 7 | Garage or congratulations with conditional finish |
| 4 | 1 | Car selection and victory playback |
| 5 | 4 | Editor selection |
| 6, 7 | 3, 2 | Wheel indicators, timed effects and persistence |

## Host interface

`DispatchMenu` projects only the fields used here. Supply valid scene and object indices, loaded frame lists, a video directory fitting the original 256-byte path buffer, and animation storage. The original objects have an 88-byte stride, with their frame list at offset 32, coordinates at 40 and 44, initial frame at 56 and current frame at 60. For the separate object drawer in `../menu.h`, populate its frame field from current and supply the additional kind and action fields from host data.

`MenuCall` binds each synchronous command to a host implementation. The site list in `check.py` follows enum order. Arguments omitted in the table are zero. Only four commands return values. String and table pointers are borrowed for the call.

| Command without MENU_ prefix | Payload | Return |
|---|---|---|
| BACKGROUND | width, height, source, destination. Origin is always (0,0) | |
| SPRITE | x, y, frame, destination. Flags always 15, signed coordinates in low 32 bits | |
| CHOICES, HIGHLIGHT | framebuffer | |
| HIT_TEST | | signed index in low 32 bits |
| SOUND, SELECT_ITEM | sound ID or choice index | |
| CLOCK_MS, AUDIO_TIME | | unsigned milliseconds |
| RELEASE_EFFECT | effect handle | |
| OPEN_WHEELS | path, mode | stream or zero |
| WRITE_WHEELS | wheel rows, element size, byte count, stream | |
| CLOSE_WHEELS | stream | |
| CLEAR_BUFFER | framebuffer, fill byte, length | |
| PLAY_VIDEO | video path, audio path | |
| SOUNDTRACK, RESUME_AUDIO, SET_PALETTE | track or palette handle | |

Wheel rows have five 32-bit fields. For the original save format the host writes these in little-endian order. Failed opens still leave the unlock in memory. The victory path bounds the filename construction for safety.

## Verification

Run `python check.py /path/to/STUNT.EXE` with Unicorn and a C11 compiler. The harness compiles a temporary isolated library and emulates the original function with direct calls stubbed. It compares call order and arguments, paths, save payload, global fields, frame counters, object resets and animation fields in 640 cases. These cover all eight kinds and two invalid values, deadline boundaries, unsigned wrap, failed opens, different sound options and scene changes during the finish callback. The checks do not establish the behavior of external routines, rendering, disk writes or audio playback.
