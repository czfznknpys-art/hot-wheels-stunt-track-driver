#ifndef STUNT_AUDIO_H
#define STUNT_AUDIO_H
#include <stddef.h>
#include <stdint.h>

/* All views borrow their input. PCM payloads are little endian. */
typedef struct {
    const uint8_t *data;
    size_t size;
    uint32_t rate, bits, packed;
    char name[13];
} AudioClip;
typedef struct { int predictor, index; } AudioState;

int audio_open(const uint8_t *, size_t, AudioClip *);
uint32_t audio_bank_count(const uint8_t *, size_t);
int audio_bank_clip(const uint8_t *, size_t, uint32_t, AudioClip *);
/* Zero state at the beginning of each track. Output needs room for 'samples'. */
void audio_decode(AudioState *, const uint8_t *, int16_t *, size_t samples);
/* Advance a packed clip in whole bytes. Returns number of samples written. */
size_t audio_read(AudioClip *, AudioState *, int16_t *, size_t capacity);

/* Each non-empty slot owns a duplicate handle in the host backend. */
typedef struct { int occupied, ttl; } AudioSlot;
typedef struct {
    int enabled, master, reserved, max_sample, count;
    AudioSlot *slots;
    void *ctx;
    int (*playing)(void *, int);
    void (*release)(void *, int);
    int (*duplicate)(void *, int slot, int sample);
    int (*play)(void *, int slot, int loop);
    void (*frequency)(void *, int, int);
    void (*pan)(void *, int, int);
    void (*volume)(void *, int, int);
    void (*stop)(void *, int);
    int last_channel;
} AudioMixer;
typedef struct { int sample, channel; } AudioEffect;
/* playing, duplicate, play return nonzero for playing / success. */
int audio_play(AudioMixer *, AudioEffect *, int loop, int volume, int pan, int frequency);
int audio_playing(AudioMixer *, int);
int audio_release(AudioMixer *, int);
int audio_available(AudioMixer *);
int audio_duplicate(AudioMixer *, int sample, int channel);
int audio_prepare(AudioMixer *, int sample);
int audio_start(AudioMixer *, int channel, int background, int loop);
int audio_play_sample(AudioMixer *, int sample, int loop);
void audio_frequency(AudioMixer *, int channel, int value);
void audio_pan(AudioMixer *, int channel, int value);
void audio_volume(AudioMixer *, int channel, int value);
void audio_stop(AudioMixer *, int channel);
#endif
