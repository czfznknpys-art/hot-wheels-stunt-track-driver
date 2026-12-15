#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

void *crt_move(void *dst, const void *src, uint32_t bytes)
{
    return memmove(dst, src, bytes);
}

void crt_copy_forward(uint8_t *dst, const uint8_t *src, uint32_t bytes)
{
    while (bytes--) *dst++ = *src++;
}

uint8_t *crt_fill_words(uint8_t *dst, uint32_t pattern, uint32_t words)
{
    for (; words; --words) {
        memcpy(dst, &pattern, 4);
        dst += 4;
    }
    return dst;
}

uint8_t *crt_fill_bytes(uint8_t *dst, uint32_t pattern, uint32_t count)
{
    while (count && ((uintptr_t)dst & 3)) {
        *dst++ = (uint8_t)pattern;
        pattern = (pattern >> 8) | (pattern << 24);
        --count;
    }
    dst = crt_fill_words(dst, pattern, count / 4);
    /* The three-byte tail uses DL twice, even for a nonuniform pattern. */
    if ((count & 3) >= 1) dst[0] = (uint8_t)pattern;
    if ((count & 3) >= 2) dst[1] = (uint8_t)(pattern >> 8);
    if ((count & 3) == 3) dst[2] = (uint8_t)pattern;
    return dst;
}

void crt_stamp(uint64_t ticks, uint64_t *start)
{
    *start = ticks;
}

uint32_t crt_elapsed(uint64_t ticks, const uint64_t *start, uint64_t *total)
{
    uint64_t delta = ticks - *start;
    *total += delta;
    return (uint32_t)delta;
}

int crt_heap_extent(uint32_t *bytes, uint32_t minimum)
{
    uint32_t size = (*bytes + 11u) & ~7u;
    if (!size) return 0;
    *bytes = size;
    if (size > UINT32_MAX - 60) return 0;
    size += 60;
    if (size < minimum) size = minimum & ~1u;
    *bytes = size;
    if (size > UINT32_MAX - 4095) return 0;
    *bytes = (size + 4095) & ~4095u;
    return *bytes != 0;
}

uint32_t crt_narrow_length(const uint8_t *s, uint32_t limit)
{
    uint32_t n = 0;
    while (n < limit && s[n]) ++n;
    return n;
}

uint32_t crt_wide_length(const uint16_t *s, uint32_t limit)
{
    uint32_t n = 0;
    while (n < limit && s[n]) ++n;
    return n;
}

void crt_upper(uint8_t *s)
{
    for (; *s; ++s)
        if (*s >= 'a' && *s <= 'z') *s -= 32;
}

const char *crt_format_flags(const char *s, uint8_t *flags, char *pad)
{
    *flags = 0;
    for (;; ++s) {
        switch (*s) {
        case '-': *flags |= 8; break;
        case '#': *flags |= 1; break;
        case '+': *flags = (*flags | 4) & ~2; break;
        case ' ': if (!(*flags & 4)) *flags |= 2; break;
        case '0': *pad = '0'; break;
        default: return s;
        }
    }
}

/* The caller supplies enough width for every digit. */
void crt_hex(uint32_t value, char *dst, unsigned width)
{
    dst[width] = 0;
    while (width) {
        dst[--width] = "0123456789abcdef"[value & 15];
        value >>= 4;
    }
}

void crt_fixed(char *dst, int32_t value, int *precision)
{
    if (*precision == -1) *precision = 4;
    uint32_t magnitude = (value < 0) ? 0u - (uint32_t)value : (uint32_t)value;
    if (value < 0) *dst++ = '-';
    unsigned frac = magnitude & 65535;
    char *p = dst + sprintf(dst, "%u", (unsigned)(magnitude >> 16));
    if (*precision) *p++ = '.';
    for (int i = 0; i < *precision; ++i) {
        frac *= 10;
        *p++ = '0' + (frac >> 16);
        frac &= 65535;
    }
    *p = 0;
    if (frac < 32768) return;
    while (p > dst) {
        --p;
        if (*p == '.') continue;
        if (*p != '9') {
            ++*p;
            return;
        }
        *p = '0';
    }
    memmove(dst + 1, dst, strlen(dst) + 1);
    *dst = '1';
}

long double crt_truncate(long double x)
{
    return truncl(x);
}

static long double row_product(const float *m, long double x, long double y, long double z, int row)
{
    const float *r = m + row * 3;
    if (row == 2) return y * r[1] + (z * r[2] + x * r[0]);
    return x * r[0] + (y * r[1] + z * r[2]);
}

void crt_rotate_int(const float *m, int32_t *x, int32_t *y, int32_t *z)
{
    int32_t v[] = {*x, *y, *z};
    int32_t *out[] = {x,y,z};
    for (int i = 0; i < 3; i++) {
        long double n = nearbyintl(row_product(m,v[0],v[1],v[2],i));
        *out[i] = n <= INT32_MAX && n >= INT32_MIN ? (int32_t)n : INT32_MIN;
    }
}

void crt_rotate_float(const float *m, float *v)
{
    float x = v[0], y = v[1], z = v[2];
    for (int i = 0; i < 3; i++) v[i] = (float)row_product(m,x,y,z,i);
}
