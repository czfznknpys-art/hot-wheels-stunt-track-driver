#ifndef STUNT_JAM_H
#define STUNT_JAM_H
#include <stddef.h>
#include <stdint.h>

/* The caller owns the input stream and the two width*height frame buffers.
   No allocation or platform services are required by the reader. */
typedef struct {
    const uint8_t *data;
    size_t length, cursor;
    uint32_t width, height, frames, offsets[4096];
    uint8_t *slot[2];
    uint8_t rgb[768], lookup[16][256], mask[256];
    unsigned reserved, first_column;
#ifdef __EMSCRIPTEN__
    const uint8_t *jpeg;
    uint32_t jpeg_size;
#endif
} Jam;

typedef enum { JAM_ALTERNATE, JAM_INDEX, JAM_SEEK } JamMode;
int jam_open(Jam *, const uint8_t *, size_t, uint8_t *, size_t);
int jam_read(Jam *, JamMode, unsigned);
int jam_set_reservation(Jam *, unsigned);
int jam_mask_range(Jam *, unsigned, unsigned);
void jam_clear_mask(Jam *);
#endif
