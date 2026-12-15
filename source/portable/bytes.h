#ifndef STUNT_PORTABLE_BYTES_H
#define STUNT_PORTABLE_BYTES_H

#include <stdint.h>

/* Disc and save words are little-endian and need not be naturally aligned. */
static inline uint16_t stunt_read16(const void *src)
{
    const unsigned char *p = src;
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static inline uint32_t stunt_read32(const void *src)
{
    const unsigned char *p = src;
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline void stunt_write16(void *dst, uint16_t value)
{
    unsigned char *p = dst;
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

static inline void stunt_write32(void *dst, uint32_t value)
{
    unsigned char *p = dst;
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

/* Interpret two's-complement values without out-of-range signed casts. */
static inline int32_t stunt_signed32(uint32_t value)
{
    return value <= INT32_MAX ? (int32_t)value : -1 - (int32_t)(UINT32_MAX - value);
}

static inline int32_t stunt_read_i32(const void *src)
{
    return stunt_signed32(stunt_read32(src));
}

static inline int16_t stunt_read_i16(const void *src)
{
    uint16_t value = stunt_read16(src);
    return value <= INT16_MAX ? (int16_t)value : (int16_t)(-1 - (int)(UINT16_MAX - value));
}

#endif
