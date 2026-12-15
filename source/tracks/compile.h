#ifndef STUNT_COMPILE_H
#define STUNT_COMPILE_H
#include "../times.h"
#include <stddef.h>
typedef struct {
    int32_t id, orientation;
    float seconds;
} PlacedPiece;
int compile_course(const PlacedPiece *pieces, size_t count, unsigned slot,
                   int changed, Times *times, uint8_t *sequence, size_t capacity,
                   void (*service_audio)(void *), void *context);
#include "../garage/garage.h"
int compile_garage(const Garage *, unsigned, Times *, uint8_t *, size_t,
                   void (*)(void *), void *);
#endif
