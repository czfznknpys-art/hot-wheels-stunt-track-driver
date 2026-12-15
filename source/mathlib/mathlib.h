#ifndef STUNT_MATHLIB_H
#define STUNT_MATHLIB_H
#include "../models/models.h"

void quarter_offset(int angle, int distance, int *x, int *z);
void half_offset(int angle, int distance, int *x, int *z);
float (*instance_rotated(Instance *object))[3];
void instance_basis(Instance *object, int x, int y, int z, int u, int v, int w, int order);
void instance_shared(Instance *object, int shared);
unsigned count_indices(const uint16_t *indices, const uint32_t *faces);
int alpha_path(char *dst, size_t capacity, const char *dir, int first, int second);
char *bounded_copy(char *dst, const char *src, size_t count);
int bounded_compare(const unsigned char *left, const unsigned char *right, size_t count);
uint32_t decimal_value(const char *text);
int ascii_lower(int value);

typedef struct {
    uint32_t error, os_error, seed;
} ThreadValues;

uint32_t *seed_pointer(ThreadValues *values);
void seed_random(ThreadValues *values, uint32_t seed);
void runtime_error(ThreadValues *values, uint32_t code);
void access_denied(ThreadValues *values);
void bad_address(ThreadValues *values);
int bad_descriptor(ThreadValues *values);
void system_error(ThreadValues *values, uint32_t code);
#endif
