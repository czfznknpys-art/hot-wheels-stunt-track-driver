#ifndef STUNT_VIDEO_H
#define STUNT_VIDEO_H
#include <stddef.h>
#include <stdint.h>
typedef struct { int left,top,right,bottom; } Clip;
typedef struct {
    uint32_t deadline, rate, last_tick, samples, elapsed, measured;
} MovieClock;
int movie_due(MovieClock *, uint32_t tick, uint32_t sample);
void palette_entries(const uint8_t *rgb, uint8_t *entries);
void expand_rows(const uint8_t *src, uint8_t *dst, unsigned w, unsigned h, unsigned gap);
void copy_rows(const uint8_t *src, uint8_t *dst, unsigned w, unsigned pitch, unsigned h, unsigned skip);
void clip_copy(const uint8_t *src, uint8_t *dst, int x, int y, int w, int h, int pitch, Clip bounds);
#endif
