#include "persistence.h"
#include "../portable/bytes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int transfer(const char *dir, const char *name, uint8_t *dst,
                    const uint8_t *src, size_t size)
{
    if (!dir || !*dir || (!dst && !src))
        return 0;
    size_t len = strlen(dir);
    if (len > SIZE_MAX - strlen(name) - 2)
        return 0;
    size_t cap = len + strlen(name) + 2;
    char *path = malloc(cap);
    if (!path)
        return 0;
    snprintf(path, cap, "%s/%s", dir, name);
    FILE *fp = fopen(path, dst ? "rb" : "wb");
    free(path);
    if (!fp)
        return 0;
    size_t n = dst ? fread(dst, 1, size, fp) : fwrite(src, 1, size, fp);
    return fclose(fp) == 0 && n == size;
}

int save_times(const char *dir, const Times *t)
{
    uint8_t data[480];
    times_pack(t, data);
    return transfer(dir, "times.dat", NULL, data, sizeof data);
}

int load_times(const char *dir, Times *t)
{
    uint8_t data[480];
    times_pack(t, data);
    int ok = transfer(dir, "times.dat", data, NULL, sizeof data);
    times_unpack(t, data);
    return ok;
}

int reset_times(const char *dir, Times *t, uint32_t *seed)
{
    times_default(t, seed);
    return save_times(dir, t);
}

static void pack_switches(const uint32_t values[7], uint8_t data[28])
{
    for (unsigned i = 0; i < 7; ++i)
        stunt_write32(data + 4*i, values[i]);
}

int save_switches(const char *dir, const uint32_t values[7])
{
    uint8_t data[28];
    pack_switches(values, data);
    return transfer(dir, "onoff.dat", NULL, data, sizeof data);
}

int load_switches(const char *dir, uint32_t values[7])
{
    uint8_t data[28];
    pack_switches(values, data);
    int ok = transfer(dir, "onoff.dat", data, NULL, sizeof data);
    for (unsigned i = 0; i < 7; ++i) {
        const uint8_t *p = data + 4*i;
        values[i] = stunt_read32(p);
    }
    return ok;
}

/* Tracks use the selected scene's byte block. The wheel has a separate pair
 * of pointer and length globals. Keep both blocks in their original layout. */
int save_tracks(const char *dir, const uint8_t *src, size_t size)
{
    return transfer(dir, "tracks.dat", NULL, src, size);
}

int load_tracks(const char *dir, uint8_t *dst, size_t size)
{
    return transfer(dir, "tracks.dat", dst, NULL, size);
}

int save_wheel(const char *dir, const uint8_t *src, size_t size)
{
    return transfer(dir, "wheel.dat", NULL, src, size);
}

int load_wheel(const char *dir, uint8_t *dst, size_t size)
{
    return transfer(dir, "wheel.dat", dst, NULL, size);
}
