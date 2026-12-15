#include "display.h"
#include "../video.h"
#include <string.h>

/* 00435a03 copies whole doublewords. The 240-line path discards any tail. */
static void copy_words(uint8_t *dst, const uint8_t *src, unsigned count)
{
    memcpy(dst, src, (size_t)count * 4);
}

/* 004316d8. Preserve four rows per group of five, plus every sixth group's
 * fifth row after group zero. Output row 199 always uses source row 239. */
static void reduce_240(const uint8_t *src, unsigned width, uint8_t *dst, unsigned pitch)
{
    unsigned out = 0;
    for (unsigned group = 0; group < 48; ++group) {
        unsigned count = (group && group % 6 == 0) ? 5 : 4;
        for (unsigned i = 0; i < count; ++i) {
            size_t row = group * 5 + i;
            copy_words(dst + (size_t)out * pitch, src + row * width, width / 4);
            ++out;
        }
    }
    copy_words(dst + (size_t)out * pitch, src + (size_t)239 * width, width / 4);
}

/* Indexed copy used by 00414e88 and by headless callers. */
int display_frame(const uint8_t *src, unsigned width, unsigned source_height,
                  unsigned output_height, uint8_t *dst, unsigned pitch)
{
    if (!src || !dst || !width || !output_height || pitch < width ||
        source_height < output_height || source_height > SIZE_MAX / width ||
        output_height > SIZE_MAX / pitch)
        return 0;
    if (source_height == 240 && output_height == 200)
        reduce_240(src, width, dst, pitch);
    else
        copy_rows(src, dst, width, pitch, output_height, 0);
    return 1;
}

/* 00414e88. The 480-line mode writes directly to the primary surface. */
int display_present(const DisplayHost *host, int active, const uint8_t *src,
                    unsigned width, unsigned source_height, unsigned output_height)
{
    enum DisplayTarget target = output_height == 480 ? DISPLAY_FRONT : DISPLAY_BACK;
    uint8_t *pixels = NULL;
    unsigned pitch = 0;
    if (!active || host->restore(target) || host->lock(target, 1, &pixels, &pitch))
        return 0;
    int copied = display_frame(src, width, source_height, output_height, pixels, pitch);
    host->unlock(target);
    if (copied && target == DISPLAY_BACK)
        host->flip(1);
    return copied;
}

/* 00414fe4. The clear uses the physical display height. */
void display_clear(uint8_t *src, unsigned width, unsigned output_height)
{
    if (src && width && output_height <= SIZE_MAX / width)
        memset(src, 0, (size_t)width * output_height);
}

/* 00416020 */
int display_vblank(const DisplayHost *host)
{
    return host->wait_vblank(1);
}

/* Software equivalent of scanning out an indexed surface through a palette. */
int display_rgb(const uint8_t *src, unsigned width, unsigned height,
                unsigned pitch, const uint8_t rgb[768], uint8_t *packed_rgb)
{
    if (!src || !rgb || !packed_rgb || !width || !height || pitch < width ||
        height > SIZE_MAX / pitch || height > SIZE_MAX / width / 3)
        return 0;
    for (unsigned y = 0; y < height; ++y) {
        const uint8_t *row = src + (size_t)y * pitch;
        for (unsigned x = 0; x < width; ++x) {
            memcpy(packed_rgb, rgb + 3 * row[x], 3);
            packed_rgb += 3;
        }
    }
    return 1;
}
