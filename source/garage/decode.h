#ifndef STUNT_GARAGE_DECODE_H
#define STUNT_GARAGE_DECODE_H

#include "garage.h"
#include "../portable/bytes.h"
#include <float.h>
#include <string.h>

/* The PC pointer and GAR1 inline representation share a 44-byte prefix.
   Both store four 11-word connection records in orientation order. */
static inline int garage_decode_piece(Piece *piece, const uint8_t *header,
                                      const uint8_t *shapes)
{
    memcpy(piece->name, header, 32);
    piece->sprite = stunt_read_i32(header + 32);
    piece->orientation = stunt_read_i32(header + 36);
    _Static_assert(sizeof(float) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24 &&
                   FLT_MAX_EXP == 128, "binary32 required");
    uint32_t bits = stunt_read32(header + 40);
    memcpy(&piece->seconds, &bits, sizeof bits);
    for (unsigned j = 0; j < 4; ++j) {
        const uint8_t *q = shapes + 44*j;
        Connection c = {
            stunt_read_i32(q),      stunt_read_i32(q + 4),
            stunt_read_i32(q + 8),  stunt_read_i32(q + 12),
            stunt_read_i32(q + 16), stunt_read_i32(q + 20),
            stunt_read_i32(q + 24), stunt_read_i32(q + 28),
            stunt_read_i32(q + 32), stunt_read_i32(q + 36),
            stunt_read_i32(q + 40)
        };
        if ((uint32_t)c.next > 3 && c.next != 99) return 0;
        piece->shapes[j] = c;
    }
    return 1;
}

#endif
