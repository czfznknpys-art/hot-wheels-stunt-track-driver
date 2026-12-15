#ifndef STUNT_TIMES_H
#define STUNT_TIMES_H
#include <stdint.h>
typedef struct { int32_t time, id; } TimeEntry;
typedef struct { TimeEntry group[12][5]; } Times;
typedef struct { uint32_t first,second,third; } Placements;
/* 00433ade returns a single seed slot for the main game thread. */
extern uint32_t game_random_seed;
/* 00433ae8. Also used by the standalone sound adapter. */
static inline uint32_t watcom_random15(uint32_t *seed) {
    *seed=*seed*1103515245u+12345u;
    return (*seed>>16)&0x7fffu;
}
uint32_t random15(uint32_t *seed);
void times_default(Times *,uint32_t *seed);
void times_shift(Times *,unsigned group,unsigned position);
void times_insert(Times *,unsigned group,int32_t time,Placements *);
void times_unpack(Times *, const uint8_t data[480]);
void times_pack(const Times *, uint8_t data[480]);
#endif
