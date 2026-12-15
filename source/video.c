#include "video.h"
#include <string.h>

/* Inner timing logic in 00413b60 and 00413d44. The clock starts with
   deadline = start_tick * rate. The paired audio path uses rate 20.
   Preserve 32-bit wrap and advance only one frame per poll. */
int movie_due(MovieClock *c, uint32_t tick, uint32_t sample) {
    uint32_t delta=tick*c->rate-c->deadline;
    if (delta<1000 || delta>INT32_MAX) return 0;
    c->elapsed+=sample-c->last_tick;
    ++c->samples;
    if (c->elapsed>250) {
        c->measured=c->samples*1000/c->elapsed;
        c->samples=c->elapsed=0;
    }
    c->deadline+=1000;
    c->last_tick=sample;
    return 1;
}

/* 00416088 up to the DirectDraw palette call. */
void palette_entries(const uint8_t *rgb, uint8_t *entries) {
    for (unsigned i=0; i<256; ++i) {
        memcpy(entries+4*i,rgb+3*i,3);
        entries[4*i+3]=0;
    }
}

/* 004160cc up to presentation. The gap is left untouched. */
void expand_rows(const uint8_t *src, uint8_t *dst, unsigned w, unsigned h, unsigned gap) {
    for (unsigned y=0; y<h; ++y) {
        uint8_t *row=dst+y*(2*(size_t)w+gap);
        for (unsigned x=0; x<w; ++x) {
            row[2*x]=row[2*x+1]=*src++;
        }
    }
}

/* 00410f8c (skip=0) and 00410fc4. All pitches are in bytes. */
void copy_rows(const uint8_t *src, uint8_t *dst, unsigned w, unsigned pitch, unsigned h, unsigned skip) {
    for (unsigned y=0; y<h; ++y)
        memcpy(dst+(size_t)y*pitch,src+(size_t)y*(w+(size_t)skip),w);
}

/* 00410129 and 004103dc differ in which global viewport they select.
   Coordinates are inclusive and both surfaces are indexed, one byte per pixel.
   The original scratch globals are local here. Buffers must not overlap. */
void clip_copy(const uint8_t *src, uint8_t *dst, int x, int y, int w, int h, int pitch, Clip bounds) {
    int64_t left=x>bounds.left ? x : bounds.left;
    int64_t top=y>bounds.top ? y : bounds.top;
    int64_t right=(int64_t)x+w-1, bottom=(int64_t)y+h-1;
    if (right>bounds.right) right=bounds.right;
    if (bottom>bounds.bottom) bottom=bounds.bottom;
    if (right<left || bottom<top || left<0 || top<0 || right>=pitch) return;
    for (int64_t row=top; row<=bottom; ++row)
        memcpy(dst+row*pitch+left,src+(row-y)*w+(left-x),right-left+1);
}
