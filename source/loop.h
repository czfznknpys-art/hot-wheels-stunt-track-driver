#ifndef STUNT_LOOP_H
#define STUNT_LOOP_H
#include "input.h"

typedef struct {
    MenuInput input;
    uint32_t started, previous, deadline, frames, last, pending, sampled, due, event;
    uint32_t cursor_visible, cursor_present, transient;
    int32_t width, height;
    uint8_t *screen; /* 640 by 480 indexed bytes when present */
} GameLoop;

typedef struct {
    uint32_t (*ticks)(void);
    void (*begin)(unsigned);
    int (*pump)(void);
    void (*input)(GameLoop *);
    void (*audio_state)(void);
    void (*audio_service)(void);
    void (*dispatch)(GameLoop *);
    void (*delayed)(unsigned);
    void (*glyph)(int,int,unsigned,unsigned);
    void (*cursor)(int,int,unsigned);
    void (*present)(void);
    void (*black_palette)(void);
} LoopServices;

void game_loop(GameLoop *, const LoopServices *);
#endif
