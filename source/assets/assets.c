#include "assets.h"
#include <stdlib.h>
#include <string.h>

static uint32_t le16(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8;
}

static uint32_t le32(const uint8_t *p)
{
    return le16(p) | le16(p + 2) << 16;
}

/* 4157e8. Keep the on-disk directory instead of relocating 32-bit pointers. */
int asp_open(Asset file, Asp *archive)
{
    if (!archive || !file.data || file.size < 776) return 0;
    size_t end = file.size - 768;
    uint32_t n = le32(file.data);
    if (!n || n > (end - 4) / 4) return 0;
    size_t previous = 4 + (size_t)n * 4;
    for (size_t i = 0; i < n; ++i) {
        size_t pos = le32(file.data + 4 + 4*i);
        if ((!i && pos != previous) || pos < previous || pos > end) return 0;
        previous = pos;
    }
    *archive = (Asp){file,n};
    return 1;
}

int asp_frame(const Asp *archive, uint32_t slot, Asset *frame)
{
    if (!archive || !frame || slot >= archive->count) return 0;
    Asset file = archive->file;
    const uint8_t *entry = file.data + 4 + 4*(size_t)slot;
    size_t start = le32(entry);
    size_t end = slot + 1 < archive->count ? le32(entry + 4) : file.size - 768;
    /* Some menu slots point directly at the end of the sprite area. */
    *frame = (Asset){file.data + start, end - start};
    return 1;
}

/* 415598. Destination starts at the first requested color. */
int asset_palette(Asset file, unsigned first, unsigned count, uint8_t *rgb, size_t capacity)
{
    if (!file.data || file.size < 768 || !rgb || first > 256 ||
        count > 256-first || capacity < 3*count) return 0;
    memcpy(rgb, file.data + (file.size - 768) + first*3, count*3);
    return 1;
}

/* 4154c4 */
int asset_alf(Asset file, uint8_t *table, size_t capacity)
{
    if (!file.data || file.size < 1048576 || !table || capacity < 1048576) return 0;
    memcpy(table, file.data, 1048576);
    return 1;
}

/* 41c450, cached index read only */
int asset_scn(Asset file, uint32_t offsets[2048])
{
    if (!file.data || file.size < 8192 || !offsets) return 0;
    for (unsigned i = 0; i < 2048; ++i) offsets[i] = le32(file.data + i*4);
    return 1;
}

/* 411000. MAP files on this disc use the same flat RLE stream as PCX. */
int asset_pcx(Asset file, uint8_t *pixels, size_t capacity, ImageSize *size)
{
    const uint8_t *p = file.data;
    if (!p || file.size < 128 || !pixels || !size ||
        p[0] != 10 || p[1] < 5 || p[3] != 8) return 0;
    uint32_t x = le16(p+4), y = le16(p+6);
    if (le16(p+8) < x || le16(p+10) < y) return 0;
    uint32_t w = le16(p+8)-x+1, h = le16(p+10)-y+1;
    if (w > capacity/h) return 0;
    size_t total = (size_t)w*h, pos = 128;
    size_t end = file.size;
    if (end >= 128+769 && p[end-769] == 12) end -= 769;
    for (size_t i = 0; i < total;) {
        if (pos >= end) return 0;
        uint8_t color = p[pos++];
        size_t repeat = 1;
        if (color >= 192) {
            repeat = color & 63;
            if (pos >= end) return 0;
            color = p[pos++];
            if (repeat > total - i) repeat = total - i;
        }
        memset(pixels + i, color, repeat);
        i += repeat;
    }
    *size = (ImageSize){w,h};
    return 1;
}

/* 430c20. The texture sampler uses a 256-byte pitch. */
int texture_bmp(Asset file, uint8_t *pixels, size_t capacity, ImageSize *size)
{
    const uint8_t *p = file.data;
    if (!p || file.size < 54 || !pixels || !size || p[0]!='B' || p[1]!='M' ||
        le16(p+28)!=8 || le32(p+30)) return 0;
    size_t offset = le16(p+10);
    uint32_t w = le32(p+18), h = le32(p+22);
    if (w != 256 || !h || offset > file.size || h > (file.size-offset)/256 ||
        h > capacity/256) return 0;
    for (size_t row = 0; row < h; ++row)
        memcpy(pixels + (h-row-1)*256, p + offset + row*256, 256);
    *size = (ImageSize){w,h};
    return 1;
}

/* 430cf4. The game always reads 256 BGRA entries at byte 54. */
int texture_palette(Asset file, uint8_t rgb[768])
{
    if (!file.data || file.size < 1078 || !rgb) return 0;
    const uint8_t *src = file.data + 54;
    for (unsigned i = 0; i < 256; ++i, src += 4) {
        rgb[3*i] = src[2] >> 2;
        rgb[3*i+1] = src[1] >> 2;
        rgb[3*i+2] = src[0] >> 2;
    }
    return 1;
}

/* 430eb4. Skip index zero, prefer the first match on ties. */
uint8_t texture_nearest(uint8_t r, uint8_t g, uint8_t b, const uint8_t rgb[768])
{
    unsigned best = 1;
    int distance = 766;
    for (unsigned i = 1; i < 256; ++i) {
        int d = abs(rgb[3*i]-r) + abs(rgb[3*i+1]-g) + abs(rgb[3*i+2]-b);
        if (d < distance) {
            best = i;
            distance = d;
            if (!d) break;
        }
    }
    return (uint8_t)best;
}

/* 430999..430abf within 4307fc. Watcom 433b1c truncates toward zero.
   Each face has four coordinate slots, including the spare on triangles.
   Texture storage belongs to the caller, no embedded host pointers. */
int model_faces(Asset file, ModelFace *faces, size_t capacity, uint32_t *count)
{
    _Static_assert(sizeof(float)==4, "requires binary32 floats");
    if (!file.data || !faces || !count || file.size < 8) return 0;
    uint32_t n = le32(file.data);
    if (n > capacity || n > (file.size - 8)/128) return 0;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t *coordinates = file.data + 72 + 128*i;
        for (unsigned k = 0; k < 12; ++k) {
            uint32_t bits = le32(coordinates + 4*k);
            float value;
            memcpy(&value, &bits, sizeof(value));
            if (!(value > -32769 && value < 32768)) return 0;
            faces[i].original[k/4][k%4] = (int16_t)value;
            faces[i].current[k/4][k%4] = (int16_t)value;
        }
    }
    *count = n;
    return 1;
}
