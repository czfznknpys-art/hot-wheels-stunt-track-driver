#include "sprite.h"

static uint32_t read32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int64_t origin(const uint8_t *p)
{
    uint32_t n = read32(p);
    return n > INT32_MAX ? (int64_t)n - 4294967296LL : n;
}

static unsigned scale_alpha(unsigned opacity, unsigned alpha)
{
    /* One exceptional entry in the original table at 00480040. */
    if (opacity == 12 && alpha == 14)
        return 1;
    return opacity * alpha / 15;
}

/* Shared scanline walk for 00410544, 00410a98 and 00410dac. */
int asp_draw(SpriteSurface *s, const uint8_t *frame, size_t size,
             int32_t x, int32_t y, SpriteMode mode, uint8_t opacity,
             uint8_t color, uint8_t preserve)
{
    if (!s || !s->pixels || s->left < 0 || s->top < 0 ||
        s->right < s->left || s->bottom < s->top || s->pitch <= s->right ||
        (uint64_t)s->bottom * s->pitch + s->right >= s->length ||
        !frame || size < 20 || (unsigned)mode > ASP_REPLACE || (mode == ASP_TINT && opacity > 15))
        return 0;

    if (opacity > 15)
        opacity = 15;
    const unsigned alpha = frame[0] & 1;
    const unsigned step = 1 + alpha;
    const int64_t left = x + origin(frame + 4);
    const int64_t top = y + origin(frame + 8);
    const uint32_t width = read32(frame + 12);
    const uint32_t height = read32(frame + 16);
    const int blend = mode == ASP_TINT || (mode == ASP_NORMAL && (alpha || opacity < 15));
    if (width > INT32_MAX || height > INT32_MAX || height > (size - 20) / 4 ||
        (blend && !s->blend) || (mode == ASP_REPLACE && alpha))
        return 0;
    if (!width || !height || left > s->right || left + width <= s->left)
        return 1;

    int64_t first = top < s->top ? s->top : top;
    for (int64_t py = first; py <= s->bottom && py < top + height; py++) {
        size_t pos = read32(frame + 20 + (size_t)(py - top) * 4);
        if (pos < 20 + (size_t)height * 4 || pos >= size)
            return 0;
        uint8_t *row = s->pixels + (size_t)py * s->pitch;
        int64_t px = left;
        for (;;) {
            if (size - pos < 2)
                return 0;
            unsigned skip = frame[pos++], count = frame[pos++];
            if (!count)
                break;
            px += skip;
            if (px + count > left + width || count * step > size - pos)
                return 0;
            for (unsigned i = 0; i < count; i++, px++, pos += step) {
                if (px < s->left || px > s->right)
                    continue;
                uint8_t index = frame[pos];
                if (mode == ASP_REPLACE) {
                    row[px] = index == preserve ? index : color;
                } else if (blend) {
                    unsigned level = alpha ? frame[pos + 1] : 15;
                    if (level > 15)
                        return 0;
                    if (mode == ASP_TINT)
                        index = color;
                    level = scale_alpha(opacity, level);
                    row[px] = s->blend[(level << 16) | ((unsigned)index << 8) | row[px]];
                } else {
                    row[px] = index;
                }
            }
        }
    }
    return 1;
}
