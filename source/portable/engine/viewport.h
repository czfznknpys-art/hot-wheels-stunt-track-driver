#pragma once
#if defined(__vita__) || defined(RACE_CHECK)
extern int vita_wide;
#define WIDE vita_wide
#else
#define WIDE 0
#endif
#if defined(__vita__) || defined(RACE_CHECK)
extern int race_small,skip_present;
#else
#define race_small 0
#define skip_present 0
#endif
