#include "mathlib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { TURN = 4096, DISTANCE_SCALE = 100 };
static const double radians_per_step = 3.1415926535 / (TURN / 2);

/* Multiply a normalized binary significand by a 32-bit integer. Keep
   the same 64 bits and nearest-even rounding as each x87 FMUL. */
static uint64_t multiply(uint64_t m, uint32_t factor, int *exponent)
{
    uint64_t low = (uint64_t)(uint32_t)m * factor;
    uint64_t high = (m >> 32) * factor + (low >> 32);
    uint32_t extra = high >> 32;
    m = (high << 32) | (uint32_t)low;
    unsigned shift = 0;
    for (uint32_t bits = extra; bits; bits >>= 1) ++shift;
    if (!shift) return m;
    *exponent += shift;
    uint64_t half = UINT64_C(1) << (shift-1);
    uint64_t tail = m & (2*half-1);
    m = (m >> shift) | ((uint64_t)extra << (64-shift));
    if ((tail > half || (tail == half && (m & 1))) && ++m == 0) {
        ++*exponent;
        m = UINT64_C(1) << 63;
    }
    return m;
}

static int coordinate(double component, int distance)
{
    if (!component || !distance) return 0;
    int exponent;
    double fraction = frexp(fabs(component), &exponent);
    uint64_t m = (uint64_t)ldexp(fraction,64);
    uint32_t magnitude = distance < 0 ? 0u-(uint32_t)distance : (uint32_t)distance;
    m = multiply(m,magnitude,&exponent);
    m = multiply(m,DISTANCE_SCALE,&exponent);
    /* Masked FISTP produces integer indefinite on overflow. */
    if (exponent>31) return INT32_MIN;
    if (exponent<=0) return 0;
    int truncation = (int)(m >> (64-exponent));
    return (component<0) != (distance<0) ? -truncation : truncation;
}

static void offset(unsigned angle, int distance, int *x, int *z)
{
    double radians = (angle % TURN) * radians_per_step;
    *x = coordinate(cos(radians), distance);
    *z = coordinate(-sin(radians), distance);
}

void quarter_offset(int angle, int distance, int *x, int *z)
{
    offset((unsigned)angle + TURN / 4, distance, x, z);
}

void half_offset(int angle, int distance, int *x, int *z)
{
    offset((unsigned)angle + TURN / 2, distance, x, z);
}

float (*instance_rotated(Instance *object))[3]
{
    return object->rotated;
}

void instance_basis(Instance *object, int x, int y, int z, int u, int v, int w, int order)
{
    object->basis[0][0] = x;
    object->basis[0][1] = y;
    object->basis[0][2] = z;
    object->basis[1][0] = u;
    object->basis[1][1] = v;
    object->basis[1][2] = w;
    object->order = order;
}

void instance_shared(Instance *object, int shared)
{
    object->shared = shared;
}

unsigned count_indices(const uint16_t *indices, const uint32_t *faces)
{
    unsigned count = 0;
    if (indices && faces) {
        for (unsigned i = 0; i < *faces * 4; ++i)
            if (indices[i] != UINT16_MAX)
                ++count;
    }
    return count;
}

int alpha_path(char *dst, size_t capacity, const char *dir, int first, int second)
{
    return snprintf(dst, capacity, "%s\\alpa%.2d%.2d.alp", dir, first, second);
}

char *bounded_copy(char *dst, const char *src, size_t count)
{
    return strncpy(dst, src, count);
}

int bounded_compare(const unsigned char *left, const unsigned char *right, size_t count)
{
    while (count--) {
        if (*left != *right)
            return *left - *right;
        if (!*left)
            break;
        ++left;
        ++right;
    }
    return 0;
}

uint32_t decimal_value(const char *text)
{
    while (*text == ' ' || (*text >= '\t' && *text <= '\r'))
        ++text;
    int negative = *text == '-';
    if (negative || *text == '+')
        ++text;
    uint32_t value = 0;
    while (*text >= '0' && *text <= '9')
        value = value * 10 + (*text++ - '0');
    return negative ? -value : value;
}

int ascii_lower(int value)
{
    return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
}

uint32_t *seed_pointer(ThreadValues *values)
{
    return &values->seed;
}

void seed_random(ThreadValues *values, uint32_t seed)
{
    *seed_pointer(values) = seed;
}

enum { BAD_DESCRIPTOR = 9, ACCESS_DENIED = 13, BAD_ADDRESS = 14 };

void runtime_error(ThreadValues *values, uint32_t code)
{
    values->error = code;
}

void access_denied(ThreadValues *values)
{
    runtime_error(values, ACCESS_DENIED);
}

void bad_address(ThreadValues *values)
{
    runtime_error(values, BAD_ADDRESS);
}

int bad_descriptor(ThreadValues *values)
{
    runtime_error(values, BAD_DESCRIPTOR);
    return -1;
}

void system_error(ThreadValues *values, uint32_t code)
{
    values->os_error = code;
}
