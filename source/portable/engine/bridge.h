#ifndef STUNT_PORT_BRIDGE
#define STUNT_PORT_BRIDGE
#include <stdint.h>
enum { LEFT=1, GAS=2, BRAKE=4, RIGHT=8, ROLL_LEFT=16, ROLL_RIGHT=32 };
int race_begin(const char *root, unsigned course, unsigned car);
int race_advance(int mask, unsigned ms);
int game_outro_delay(void);
void present_frame(uint32_t *dst);
enum { RACE_NORMAL=1000 };
void race_draw(uint32_t *dst,int status[15],int drop);
void race_frame(uint32_t *dst,int status[15]);
void race_audio(int16_t out[1600]);
void race_close(void);
void race_load_music(void (*callback)(int));
#endif
