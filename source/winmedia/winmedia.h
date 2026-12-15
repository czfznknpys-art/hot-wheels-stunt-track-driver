#ifndef STUNT_WINMEDIA_H
#define STUNT_WINMEDIA_H
#include <stdint.h>
#include <stdio.h>

enum { MUSIC_SLOT=16, MUSIC_BYTES=131072, SETTING_SIZE=256 };
int save_pcx(const uint8_t *pixels, const uint8_t *palette, const char *path,
             int width, int height);
typedef int (*ReadMachineString)(const char *key, const char *name, char *text, size_t size);
void read_registry_setting(ReadMachineString read, char *out);
void read_cd_directory(ReadMachineString read, char *out);
void media_message(void (*show)(const char *,const char *), const char *title,
                   const char *format, ...);
uint32_t media_word(FILE *file);
size_t media_read(FILE *file, void *out, size_t size);
long media_size(const char *path);

typedef struct {
    int (*create)(void);
    int (*cooperate)(int level);
    int (*status)(int slot);
    void (*stop)(int slot);
    void (*release)(int slot);
    int (*create_buffer)(int slot, unsigned flags, unsigned bytes, const uint8_t *format);
    int (*lock)(unsigned bytes, void **first, unsigned *a, void **second, unsigned *b);
    void (*unlock)(void *first, unsigned a, void *second, unsigned b);
} MediaHost;

typedef struct {
    int active, phase, loop;
    uint32_t consumed, total, stop_at;
    FILE *file;
    const uint8_t *cursor, *begin;
    int index, predictor;
} MusicReader;

typedef struct {
    const MediaHost *host;
    MusicReader reader;
    int slot, enabled;
    uint8_t allocated[MUSIC_SLOT+1];
    uint8_t format[24];
    void *packed, *cache;
} Media;

void media_close(MusicReader *reader);
void media_shutdown(Media *media);
void init_dsound(Media *media);
void media_file_buffer(Media *media, const char *path);
void media_default_buffer(Media *media);
void media_prepare(Media *media, const char *path);
void lock_unlock_audio_buffer(const MediaHost *host, const void *data, unsigned size);
#endif
