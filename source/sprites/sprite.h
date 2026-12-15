#ifndef HW_SPRITE_H
#define HW_SPRITE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *pixels;
    size_t length;
    int32_t pitch;
    int32_t left, right, top, bottom; /* inclusive */
    const uint8_t *blend; /* 16 x 256 x 256 bytes for blended draws */
} SpriteSurface;

typedef enum {
    ASP_NORMAL, ASP_TINT, ASP_REPLACE
} SpriteMode;

/* One ASP frame, excluding the archive index and palette. For ASP_REPLACE,
 * color replaces every index except preserve. A malformed frame can return
 * zero after partially drawing. Frame, blend and destination must be disjoint. */
int asp_draw(SpriteSurface *surface, const uint8_t *frame, size_t size,
             int32_t x, int32_t y, SpriteMode mode, uint8_t opacity,
             uint8_t color, uint8_t preserve);

#endif
