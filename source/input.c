#include "input.h"

/* 00428cd4 */
void take_motion(MenuInput *s, int32_t *dx, int32_t *dy) {
    if (dx) { *dx=s->dx; s->dx=0; }
    if (dy) { *dy=s->dy; s->dy=0; }
}

static float clamp(float x, float upper) {
    return x<0 ? 0 : x>upper ? upper : x;
}

#define BIT(n) (1u << (n))
/* 0041e5cc after platform polling. Effect and menu callbacks are reported
   to the host as flags. The host supplies the transition tick. */
unsigned update_menu_input(MenuInput *s, uint32_t now) {
    unsigned actions=0, directions=s->keyboard|s->pad;
    int32_t dx,dy;
    take_motion(s,&dx,&dy);
    float step=s->rate>0 ? (float)((60.0L/s->rate)*4.0L) : 0;
    s->x=(float)((double)s->x+dx);
    s->y=(float)((double)s->y+dy);
    if (directions&UP) s->y-=step;
    if (directions&DOWN) s->y+=step;
    if (directions&LEFT) s->x-=step;
    if (directions&RIGHT) s->x+=step;
    unsigned pressed=s->down&s->latched;
    const unsigned chord=BIT(CHORD1)|BIT(CHORD2)|BIT(CHORD3);
    if ((pressed&chord)==chord) {
        s->latched&=~chord;
        actions|=SHOW_CHORD;
    }
    s->x=clamp(s->x,640);
    s->y=clamp(s->y,480);
    const unsigned primary=BIT(PRIMARY_MOUSE)|BIT(PRIMARY_KEY1)|BIT(PRIMARY_KEY2)|BIT(PRIMARY_PAD);
    if ((pressed&primary) && !s->blocked) {
        s->latched&=~primary;
        s->primary=1;
        actions|=PLAY_EFFECT;
    }
    if (pressed&(BIT(SECONDARY_MOUSE)|BIT(SECONDARY_KEY)|BIT(SECONDARY_PAD))) {
        /* The retail code clears the primary mouse latch here. */
        s->latched&=~(BIT(SECONDARY_KEY)|BIT(SECONDARY_PAD)|BIT(PRIMARY_MOUSE));
        s->secondary=1;
    }
    if (pressed&BIT(EXIT_KEY)) {
        s->latched&=~BIT(EXIT_KEY);
        if (!s->blocked) s->exit_requested=1;
    }
    if ((pressed&BIT(TRANSITION_KEY)) && !s->changing) {
        s->latched&=~BIT(TRANSITION_KEY);
        s->changing=1;
        s->changed_at=now;
        actions|=TRANSITION;
    }
    return actions;
}
