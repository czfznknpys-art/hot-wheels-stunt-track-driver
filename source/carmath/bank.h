#ifndef STUNT_BANK_H
#define STUNT_BANK_H
#include <stdint.h>
#include <stdio.h>

enum { VOICES=32, SAMPLES=128, OFFSET_COUNT=1024, GROUP_COUNT=1000, VARIANTS=48 };
typedef struct {
    uint8_t *first, *second;
    uint32_t first_size, second_size;
} LockedAudio;

typedef struct {
    void (*release)(void *buffer);
    int (*stop)(void *buffer);
    int (*lock)(void *buffer, uint32_t size, LockedAudio *audio);
    int (*unlock)(void *buffer, const LockedAudio *audio);
    int (*create)(void *device, uint32_t flags, uint32_t bytes, void **output);
} BufferOps;

typedef struct {
    void **voices, **samples;
    int voice_count, sample_count, reserved, enabled, master;
    const BufferOps *ops;
} BankBuffers;

typedef struct {
    int clips[VARIANTS];
    int count;
} SoundGroup;

typedef struct {
    int base, last_group;
    int offsets[OFFSET_COUNT];
    SoundGroup groups[GROUP_COUNT];
} BankIndex;

int bank_allocate_voices(BankBuffers *, int count);
void bank_release_samples(BankBuffers *);
int bank_allocate_samples(BankBuffers *, int count);
void bank_enable(BankBuffers *, int enabled);
int bank_init(BankBuffers *);
int bank_stop(BankBuffers *, int index);
void bank_master(BankBuffers *, int master);
int bank_header_count(FILE *);
void bank_offsets(FILE *, int count, BankIndex *);
int bank_register(BankIndex *, const char *name);
void bank_base(BankIndex *, const char *name);
FILE *bank_open(const char *name);
int bank_read_word(FILE *);
int bank_count(FILE *);
int bank_close(FILE *);
int bank_seek_clip(FILE *, int index);
int bank_release_sample(BankBuffers *, int index);
uint32_t bank_read_block(FILE *, void *dest, uint32_t size);
int bank_read_wave(FILE *, uint8_t format[24]);
void *create_sound_buffer(const BufferOps *, void *device, uint32_t bytes);
int bank_stream_buffer(const BufferOps *, FILE *, void *buffer, uint32_t size);
int bank_copy_buffer(const BufferOps *, const uint8_t *source, void *buffer, uint32_t size);
#endif
