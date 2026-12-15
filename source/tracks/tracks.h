#ifndef STUNT_TRACKS_H
#define STUNT_TRACKS_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
    uint32_t requested, selected, garage, target_ms, remaining_ms, parameter;
    char base[40], video[120], scene[120];
} TrackConfig;
int track_config(TrackConfig *, uint32_t index, const char *directory);
int track_records(int32_t rows[3000][12], const uint8_t *data, size_t size);
#endif
