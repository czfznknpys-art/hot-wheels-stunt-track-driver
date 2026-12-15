#include "bank.h"
#include <stdlib.h>
#include <string.h>

enum { COUNT_POSITION=124, INDEX_POSITION=128, NAME_POSITION=16,
       WAVE_POSITION=28, RESERVED_SAMPLES=5, SOUND_FLAGS=0xe8 };

int bank_allocate_voices(BankBuffers *b, int count) {
    if (b->voices) return 0;
    // Stop accepts slot count. Keep a trailing null slot for the retail test.
    if (count < 0) return 0;
    b->voices = calloc((size_t)count + 1, sizeof *b->voices);
    if (!b->voices) return 0;
    b->voice_count = count;
    return 1;
}

void bank_release_samples(BankBuffers *b) {
    for (int i = 0; i < SAMPLES; ++i)
        bank_release_sample(b, i);
}

int bank_allocate_samples(BankBuffers *b, int count) {
    if (b->samples) return 1;
    // Release also accepts slot count, including during the 128-slot sweep.
    if (count < 0) return 0;
    b->samples = calloc((size_t)count + 1, sizeof *b->samples);
    if (!b->samples) return 0;
    b->sample_count = count;
    b->reserved = count - RESERVED_SAMPLES;
    return 1;
}

void bank_enable(BankBuffers *b, int enabled) {
    b->enabled = enabled;
}

int bank_init(BankBuffers *b) {
    bank_allocate_voices(b, VOICES);
    bank_allocate_samples(b, SAMPLES);
    // Retail returns success even if either allocation failed.
    return 1;
}

int bank_stop(BankBuffers *b, int index) {
    if (index < 0 || index > b->voice_count) return 0;
    void *buffer = b->voices[index];
    return !buffer || !b->ops->stop(buffer);
}

void bank_master(BankBuffers *b, int master) {
    b->master = master;
}

/* Watcom computes seek positions and sample identifiers in 32 bits,
   including when the host uses 64-bit long for fseek. */
static int signed_word(uint32_t bits) {
    return bits <= INT32_MAX ? (int)bits : -1 - (int)(UINT32_MAX - bits);
}

static int decode_word(const uint8_t word[4]) {
    return signed_word(word[0] | word[1] << 8 | word[2] << 16 | (uint32_t)word[3] << 24);
}

int bank_header_count(FILE *file) {
    uint8_t word[4] = {0};
    fseek(file, COUNT_POSITION, SEEK_SET);
    if (fread(word, sizeof word, 1, file) != 1) return 0;
    return decode_word(word);
}

void bank_offsets(FILE *file, int count, BankIndex *index) {
    for (int i = 0; i < count && i < OFFSET_COUNT; ++i) {
        uint8_t word[4];
        if (fread(word, sizeof word, 1, file))
            index->offsets[i] = decode_word(word);
    }
}

int bank_register(BankIndex *index, const char *name) {
    FILE *file = bank_open(name);
    if (!file) return 0;
    int count = bank_header_count(file);
    if (count >= OFFSET_COUNT) {
        bank_close(file);
        return 0;
    }
    bank_offsets(file, count, index);
    fseek(file, NAME_POSITION, SEEK_CUR);
    for (int i = 0; i < count; ++i) {
        char label[12];
        if (!fread(label, sizeof label, 1, file)) break;
        fseek(file, signed_word((uint32_t)index->offsets[i+1] + NAME_POSITION), SEEK_SET);
        char group_text[] = {label[4], label[5], label[6], 0};
        char variant_text[] = {label[7], 0};
        int group = atoi(group_text);
        int variant = atoi(variant_text);
        if (group < 0 || group >= GROUP_COUNT) continue;
        index->groups[group].clips[variant] = signed_word((uint32_t)index->base + (uint32_t)i);
        index->groups[group].count = variant + 1;
        index->last_group = group;
    }
    bank_close(file);
    return count;
}

void bank_base(BankIndex *index, const char *name) {
    if (!*name) index->base = 0;
    FILE *file = bank_open(name);
    if (!file) return;
    index->base = bank_header_count(file);
    bank_close(file);
}

FILE *bank_open(const char *name) {
    return fopen(name, "rb");
}

int bank_read_word(FILE *file) {
    uint8_t word[4];
    if (fread(word, sizeof word, 1, file) != 1) return -1;
    return decode_word(word);
}

int bank_count(FILE *file) {
    if (fseek(file, COUNT_POSITION, SEEK_SET)) return -1;
    return bank_read_word(file);
}

int bank_close(FILE *file) {
    fclose(file);
    return 1;
}

int bank_seek_clip(FILE *file, int index) {
    if (fseek(file, signed_word(INDEX_POSITION + (uint32_t)index*4), SEEK_SET)) return -1;
    int offset = bank_read_word(file);
    if (offset == -1 || fseek(file, signed_word((uint32_t)offset + WAVE_POSITION), SEEK_SET)) return -1;
    return bank_read_word(file);
}

int bank_release_sample(BankBuffers *b, int index) {
    if (index < 0 || index > b->sample_count) return 0;
    if (b->samples[index]) {
        b->ops->release(b->samples[index]);
        b->samples[index] = NULL;
    }
    return 1;
}

uint32_t bank_read_block(FILE *file, void *dest, uint32_t size) {
    return fread(dest, size, 1, file) * size;
}

int bank_read_wave(FILE *file, uint8_t format[24]) {
    enum { WAVE=0x45564157, FMT=0x20746d66, DATA=0x61746164 };
    if (bank_read_word(file) == -1 || bank_read_word(file) != WAVE ||
        bank_read_word(file) != FMT) return -1;
    int size = bank_read_word(file);
    if (size < 0 || size > 24) return -1;
    if (bank_read_block(file, format, size) != (uint32_t)size) return -1;
    if (bank_read_word(file) != DATA) return -1;
    return bank_read_word(file);
}

void *create_sound_buffer(const BufferOps *ops, void *device, uint32_t bytes) {
    void *buffer;
    if (ops->create(device, SOUND_FLAGS, bytes, &buffer)) return NULL;
    return buffer;
}

int bank_stream_buffer(const BufferOps *ops, FILE *file, void *buffer, uint32_t size) {
    LockedAudio audio = {0};
    if (ops->lock(buffer, size, &audio)) return 0;
    audio.first_size = fread(audio.first, 1, audio.first_size, file);
    if (audio.second)
        audio.second_size = fread(audio.second, 1, audio.second_size, file);
    if (ops->unlock(buffer, &audio)) return 0;
    return audio.first_size + audio.second_size >= size;
}

int bank_copy_buffer(const BufferOps *ops, const uint8_t *source, void *buffer, uint32_t size) {
    LockedAudio audio = {0};
    if (ops->lock(buffer, size, &audio)) return 0;
    memcpy(audio.first, source, audio.first_size);
    if (audio.second)
        memcpy(audio.second, source + audio.first_size, audio.second_size);
    return !ops->unlock(buffer, &audio);
}
