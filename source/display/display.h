#ifndef HW_DISPLAY_H
#define HW_DISPLAY_H
#include <stdint.h>

/* Input rows are contiguous. All buffers must be disjoint and large enough
 * for their full row count. pitch is the indexed surface stride in bytes. */
int display_frame(const uint8_t *src, unsigned width, unsigned source_height,
                  unsigned output_height, uint8_t *dst, unsigned pitch);
int display_rgb(const uint8_t *src, unsigned width, unsigned height,
                unsigned pitch, const uint8_t rgb[768], uint8_t *packed_rgb);
void display_clear(uint8_t *src, unsigned width, unsigned output_height);

enum DisplayTarget { DISPLAY_FRONT, DISPLAY_BACK };
typedef struct {
    int (*restore)(enum DisplayTarget);
    int (*lock)(enum DisplayTarget, unsigned flags, uint8_t **pixels, unsigned *pitch);
    int (*unlock)(enum DisplayTarget);
    int (*flip)(unsigned flags);
    int (*wait_vblank)(unsigned flags);
} DisplayHost;

/* Host callbacks return zero on success. display_present returns 1 on copy. */
int display_present(const DisplayHost *host, int active, const uint8_t *src,
                    unsigned width, unsigned source_height, unsigned output_height);
int display_vblank(const DisplayHost *host);
#endif
