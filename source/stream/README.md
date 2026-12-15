# Streaming audio and offline playback

Compile `stream.c` alongside `../audio/audio.c` with C11 and the math library. The worker uses one mono 16-bit PCM ring with two 65,536-byte halves. It starts a looping buffer for tracks longer than 16,384 packed bytes. The play cursor determines when the opposite half can be decoded. Short tracks start once and immediately leave the worker. In the final refill the original adds a packed byte count to a PCM byte cursor. This unusual threshold and the zero-length refill behavior are preserved.

## Integration

Keep the source file bytes, bank views, device and stream alive at stable addresses. The device stores a pointer to itself in its callbacks. Serialize control changes with rendering. This example assumes valid inputs and one already parsed effect.

```c
static SoundStream music;
static SoundDevice device;
static AudioClip bank[1];
int16_t output[1024];

if (!audio_bank_clip(tad, tad_size, 0, &bank[0])) return 0;
if (!stream_load(&music, sag, sag_size)) return 0;
if (!sound_init(&device, 44100, bank, 1, &music)) return 0;
AudioEffect effect = {0, -1};
audio_play(&device.mixer, &effect, 0, 0, 0, 0);
sound_render(&device, output, 512);
```

Call `sound_render` repeatedly to obtain interleaved signed 16-bit stereo. Pass NULL for music to use effects alone. Use `stream_restart` to rewind an existing stream. For an external playback cursor, call `stream_service` with the current byte offset in the 131,072-byte ring instead of advancing through the offline renderer.

The software device implements 32 effect voices, integer phase accumulation, nearest-neighbor resampling, hundredth-decibel volume and pan, and saturating stereo summation. These are host choices. No Windows device, native driver timing, DirectSound loss recovery, live audio output, or Vita service is used. Stream input uses borrowed memory. Native file handle mode and direct hardware mixing remain outside the comparison.

## Checks

Run `python3 check.py /path/to/disc.iso` with pycdlib, Unicorn and cc. Append `--wav /path/to/preview.wav` to save the rendered WIN.SIG track locally. Tests compile only the two audio components. The executable runs in Unicorn with simulated DirectSound methods and file reads. All 23 SLAG payloads, first fills and lengths are checked, including memory modes 2 and 3 of 00412d8c. That entry is already listed under audio in the parent map.

The offline renderer checks both stereo channels against all 683,718 samples of WIN.SIG from the original decoder, and 8,687,151 frames from all 544 embedded PCM effects at native rates. Synthetic cases check loop, pan, attenuation, pitch, voice overlap, clipping and stop. The mixed output tests use mathematical expectations, independent of the Windows audio driver.

## Race event adapter

Build `live.c` together with `stream.c`, `../audio/audio.c` and `-lm`. The interface in `live.h` owns a single device. Serialize all calls. `live_init` copies a SIG and corresponding TID, accepting NULL and zero for either missing asset. Add CAR01.TID or the selected car bank and MENU.TID with `live_bank`. Assign `live_event` to the race callback or forward its two integer arguments. `live_render` produces stereo signed 16-bit PCM at 44,100 Hz. Call `live_close` when leaving playback.

The four digits in each effect name encode a group and a variant. The original variant selection advances the random generator twice. Here the audio generator starts at 1 independently from other game systems. The adapter keeps its allocated engine channel locally because the race callback has no result parameter. The host advances the streaming worker as samples are rendered. Pass unrelated effect and service events to other handlers if needed.

`python3 check_live.py /path/to/disc.iso` tests real track, menu and car effects, engine pitch and looping, stop and cleanup, plus 544 sample registrations and 1,532 random variant selections against x86.

### Vita background playback

Call `live_background()` after `live_init` and before the first render to opt into repeating music and extra mix headroom. The Vita menu and course use this setting. Movie playback and default callers retain one-shot playback and the original gain. The background renderer rewinds at two samples per physical ADPCM byte. This excludes the silent ring padding and keeps active effects and the fractional clock intact. The renderer halves the summed signal before PCM conversion and applies a smooth compression curve above magnitude 24,576. These are port choices. The x86 worker comparisons exercise the default settings.

The live tests check repeat boundaries for both menu formats, eight courses, four synthetic lengths, a looping engine through repeated music restarts and a stress mix of 32 simultaneous landing sounds.
