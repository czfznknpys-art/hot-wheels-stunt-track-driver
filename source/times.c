#include "times.h"
#include <string.h>

/* 00433ae8. The Watcom generator uses thread-local state in the executable. */
uint32_t game_random_seed = 1;

uint32_t random15(uint32_t *seed) {
    return watcom_random15(seed);
}

/* 0041e100, before writing saves/times.dat */
void times_default(Times *t,uint32_t *seed) {
    for (unsigned g=0;g<12;g++)
        for (unsigned i=0;i<5;i++)
            t->group[g][i]=(TimeEntry){300,(int32_t)(random15(seed)%12)};
}

/* 0041e3b0 */
void times_shift(Times *t,unsigned group,unsigned position) {
    if (group>=12 || position>=4) return;
    TimeEntry *row=t->group[group];
    memmove(row+position+1,row+position,(4-position)*sizeof *row);
}

/* 0041e270. Only the time field is replaced. A first-place tie skips
   shifting. An unplaced result leaves the existing flags untouched. */
void times_insert(Times *t,unsigned group,int32_t time,Placements *p) {
    if (group>=12) return;
    TimeEntry *row=t->group[group];
    unsigned pos=0;
    while (pos<5 && time>row[pos].time) pos++;
    if (pos==5) return;
    *p=(Placements){pos==0,pos==1,pos==2};
    if (pos==0 && time==row[0].time) return;
    times_shift(t,group,pos);
    row[pos].time=time;
}

/* 0041e180 / 0041e1bc. Host file operations remain outside these codecs. */
static uint32_t load32(const uint8_t *b) {
    return b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
void times_unpack(Times *t,const uint8_t data[480]) {
    for (unsigned i=0;i<60;i++)
        t->group[i/5][i%5]=(TimeEntry){(int32_t)load32(data+8*i),(int32_t)load32(data+8*i+4)};
}
void times_pack(const Times *t,uint8_t data[480]) {
    for (unsigned i=0;i<60;i++) {
        TimeEntry e=t->group[i/5][i%5];
        for (unsigned k=0;k<4;k++) {
            data[8*i+k]=(uint8_t)((uint32_t)e.time>>(8*k));
            data[8*i+k+4]=(uint8_t)((uint32_t)e.id>>(8*k));
        }
    }
}
