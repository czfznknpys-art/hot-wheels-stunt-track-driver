#ifndef STUNT_PERSISTENCE_H
#define STUNT_PERSISTENCE_H
#include "../times.h"
#include <stddef.h>

/* Pass an existing saves directory. A short read updates only the byte
 * prefix received. A return of 1 means the entire transfer succeeded. */
int load_times(const char *, Times *);
int save_times(const char *, const Times *);
int reset_times(const char *, Times *, uint32_t *seed);
int load_switches(const char *, uint32_t values[7]);
int save_switches(const char *, const uint32_t values[7]);
int load_tracks(const char *, uint8_t *, size_t);
int save_tracks(const char *, const uint8_t *, size_t);
int load_wheel(const char *, uint8_t *, size_t);
int save_wheel(const char *, const uint8_t *, size_t);
#endif
