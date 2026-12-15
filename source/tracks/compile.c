#include "compile.h"

/* 00425180. Caller owns the output instead of the game's global heap block.
   The orientation and duration come from descriptor offsets 0x24 and 0x28. */
int compile_course(const PlacedPiece *pieces, size_t count, unsigned slot,
                   int changed, Times *times, uint8_t *sequence, size_t capacity,
                   void (*service_audio)(void *), void *context) {
    if (slot >= 4 || count > 256 || capacity < count + 2 ||
        (!pieces && count) || !times || !sequence) return 0;
    float total = 0;
    for (size_t i = 0; i < count; ++i) {
        int dir = pieces[i].orientation;
        sequence[i] = pieces[i].id == 11 && (dir == 0 || dir == 3)
                    ? 16 : (uint8_t)pieces[i].id;
        total += pieces[i].seconds;
        if (service_audio) service_audio(context);
    }
    total += 4.0f;
    sequence[count] = 17;
    TimeEntry *row = times->group[slot + 8];
    int reset = changed || row[0].time < 0 || row[1].time < 0 || row[2].time < 0;
    for (int i = 0; i < 3; ++i) {
        /* 00433b1c sets the x87 rounding mode to truncate. */
        if (reset || row[i].time == 300) {
            double seconds = (double)total + 5 * i;
            if (!(seconds >= 0 && seconds <= 2147483647)) return 0;
            row[i].time = (int32_t)seconds;
        }
        if (row[i].time > 598) row[i].time = 599;
    }
    sequence[count + 1] = 255;
    return 1;
}

int compile_garage(const Garage *garage, unsigned slot, Times *times,
                   uint8_t *sequence, size_t capacity,
                   void (*service_audio)(void *), void *context) {
    PlacedPiece pieces[256] = {{0}};
    if (!garage || (unsigned)garage->count > 256) return 0;
    for (int i = 0; i < garage->count; ++i) {
        const Placed *p = &garage->course[i];
        if ((unsigned)p->kind >= 16 || (unsigned)p->orientation > 3) return 0;
        pieces[i] = (PlacedPiece){p->kind,p->orientation,garage->items[p->kind].seconds};
    }
    return compile_course(pieces,garage->count,slot,garage->dirty,times,
                          sequence,capacity,service_audio,context);
}
