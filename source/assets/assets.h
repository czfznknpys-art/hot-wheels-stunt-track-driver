#ifndef STUNT_ASSETS_H
#define STUNT_ASSETS_H
#include <stdint.h>
#include <stddef.h>

/* All inputs are borrowed. Outputs must have separate storage. */
typedef struct { const uint8_t *data; size_t size; } Asset;
typedef struct { Asset file; uint32_t count; } Asp;
typedef struct { uint32_t width, height; } ImageSize;

int asp_open(Asset file, Asp *archive);
int asp_frame(const Asp *archive, uint32_t slot, Asset *frame);
int asset_palette(Asset file, unsigned first, unsigned count, uint8_t *rgb, size_t capacity);
int asset_alf(Asset file, uint8_t *table, size_t capacity);
int asset_scn(Asset file, uint32_t offsets[2048]);
int asset_pcx(Asset file, uint8_t *pixels, size_t capacity, ImageSize *size);
int texture_bmp(Asset file, uint8_t *pixels, size_t capacity, ImageSize *size);
int texture_palette(Asset file, uint8_t rgb[768]);
uint8_t texture_nearest(uint8_t r, uint8_t g, uint8_t b, const uint8_t rgb[768]);
typedef struct { int16_t original[3][4], current[3][4]; } ModelFace;
int model_faces(Asset file, ModelFace *faces, size_t capacity, uint32_t *count);
#endif
