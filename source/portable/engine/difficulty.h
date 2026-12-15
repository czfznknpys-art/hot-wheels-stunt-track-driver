#pragma once
#include "app.h"
/* Zero is the unmodified engine behavior for desktop and replay clients. */
enum { LEVEL_HARD, LEVEL_MEDIUM, LEVEL_EASY };
extern int next_difficulty;
static inline const char *level_name(int level){
    return level==LEVEL_EASY?"EASY":level==LEVEL_MEDIUM?"MEDIUM":"HARD";
}
static inline int level_seconds(int seconds,int level){
    int percent=level==LEVEL_EASY?135:level==LEVEL_MEDIUM?110:100;
    return (seconds*percent+99)/100;
}
/* Stock podium times from the supplied English TIMES.DAT. Relaxed
   targets stay fixed even after faster runs enter the record table. */
static inline int medal_target(const App *a,int level,int group,int rank){
    static const int original[8][3]={
        {0,0,0},{63,67,70},{53,57,62},{56,60,64},{55,58,62},
        {86,92,96},{56,58,64},{71,74,80}
    };
    if(level==LEVEL_HARD || group<1 || group>7)
        return a->times.group[group][rank].time;
    return level_seconds(original[group][rank],level);
}
