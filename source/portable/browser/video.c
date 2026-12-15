#include <stdint.h>
void *web_pixels(void);

/* Undo 9:8 pixel duplication and strip the scanout border.
   Canvas needs opaque pixels even where the native alpha byte is unused. */
uint32_t *web_rgba(void) {
    static uint32_t frame[480][640];
    const uint32_t *scanout=web_pixels();
    for(unsigned y=0;y<480;y++) {
        const uint32_t *src=scanout+960*((9*y+7)/8);
        for(unsigned x=0;x<640;x++)
            frame[y][x]=src[(9*x+7)/8]|UINT32_C(0xff000000);
    }
    return &frame[0][0];
}

/* The engine retains this path when it changes scenes and writes saves. */
int web_open(const char *root);
int browser_open(void) {
    return web_open("/game");
}
