#ifndef STUNT_STREAM_H
#define STUNT_STREAM_H
#include "../audio/audio.h"

enum { STREAM_HALF = 65536, STREAM_BLOCK = 16384, SOUND_SLOTS = 32 };
typedef struct {
    uint32_t active, phase, long_track, consumed, total, stop_at;
    uint32_t playing, loop, ready, enabled, cursor;
    AudioState state;
    AudioClip source;
    int16_t pcm[STREAM_HALF];
} SoundStream;

/* Zero before first use. Input views must outlive playback. Cursor in PCM bytes. */
int stream_probe(const uint8_t *, size_t, AudioClip *);
int stream_load(SoundStream *, const uint8_t *, size_t);
int stream_open(SoundStream *, const AudioClip *);
void stream_restart(SoundStream *);
int stream_service(SoundStream *, uint32_t cursor);
void stream_loop(SoundStream *);
void stream_once(SoundStream *);
void stream_stop(SoundStream *);
void stream_release(SoundStream *);

typedef struct {
    const AudioClip *clip;
    uint64_t phase;
    uint32_t frequency;
    int playing, loop, pan, volume;
    double left, right;
} SoundVoice;
typedef struct {
    AudioMixer mixer;
    AudioSlot slots[SOUND_SLOTS];
    SoundVoice voices[SOUND_SLOTS];
    const AudioClip *bank;
    SoundStream *music;
    uint32_t rate;
    uint64_t remainder;
    /* Optional background mix. The source position excludes ring padding. */
    uint64_t music_sample;
    int background;
} SoundDevice;

/* Software output. Sample table and optional stream borrowed for device lifetime. */
int sound_init(SoundDevice *, uint32_t rate, const AudioClip *bank, int count, SoundStream *music);
void sound_levels(unsigned master,unsigned music,unsigned effects);
void sound_render(SoundDevice *, int16_t *stereo, size_t frames);
#endif
