#ifndef STUNT_PALETTE_H
#define STUNT_PALETTE_H

#include "../assets/assets.h"

/* A host owns the display device and front surface. Handles are opaque.
 * Create, attach and set follow the DirectDraw zero-on-success convention. */
typedef struct {
    void *handle;
    int (*create)(unsigned flags, const uint8_t *entries, void **handle);
    int (*attach)(void *handle);
    int (*set)(void *handle, unsigned flags, unsigned start,
               unsigned count, const uint8_t *entries);
    void (*release)(void *handle);
    uint8_t entries[1024];
} DisplayPalette;

int palette_from_file(Asset file, uint8_t entries[1024]);
int palette_update(DisplayPalette *display, const uint8_t entries[1024]);
int palette_black(DisplayPalette *display);
int palette_load(DisplayPalette *display, Asset file);

#endif
