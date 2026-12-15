#ifndef STUNT_INPUT_H
#define STUNT_INPUT_H
#include <stdint.h>

/* Logical input channels. Each combines the current level with an event latch. */
enum Channel {
    PRIMARY_MOUSE, PRIMARY_KEY1, PRIMARY_KEY2, PRIMARY_PAD,
    SECONDARY_MOUSE, SECONDARY_KEY, SECONDARY_PAD, EXIT_KEY,
    TRANSITION_KEY, CHORD1, CHORD2, CHORD3, CHANNEL_COUNT
};
enum Direction { UP=1, DOWN=2, LEFT=4, RIGHT=8 };
enum Action { SHOW_CHORD=1, PLAY_EFFECT=2, TRANSITION=4 };
typedef struct {
    float x, y;
    int32_t dx, dy, rate;
    uint32_t keyboard, pad, down, latched;
    uint32_t blocked, changing, primary, secondary, exit_requested, changed_at;
} MenuInput;
void take_motion(MenuInput *s, int32_t *dx, int32_t *dy);
unsigned update_menu_input(MenuInput *s, uint32_t now);
#endif
