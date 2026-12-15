#include "loop.h"
#include <stdio.h>
#include <string.h>

/* 0041d21c. Original callbacks that own device handles or game-state data
   are explicit dependencies. The 00433b1c x87 helper truncates toward zero. */
void game_loop(GameLoop *g, const LoopServices *svc) {
    svc->begin(10);
    g->started=svc->ticks();
    g->previous=svc->ticks();
    g->deadline=svc->ticks()+60000u;
    while (!g->input.exit_requested) {
        (void)svc->ticks();
        if (!svc->pump()) break;
        svc->input(g);
        svc->audio_state();
        svc->audio_service();
        svc->dispatch(g);
        if (g->pending) {
            g->sampled=svc->ticks();
            if ((int32_t)g->sampled>(int32_t)g->due) {
                g->pending=0;
                svc->delayed(g->event);
            }
        }
        if (g->input.changing) {
            if (svc->ticks()<g->input.changed_at+1000u) {
                char text[64];
                snprintf(text,sizeof text,"%dx%d",(int)g->width,(int)g->height);
                for (int i=0;text[i];++i)
                    svc->glyph(8+i*8,8,(unsigned char)text[i],15);
            } else g->input.changing=0;
        }
        if (g->cursor_visible && !g->input.blocked && g->cursor_present)
            svc->cursor((int)g->input.x,(int)g->input.y,15);
        svc->present();
        g->input.primary=0;
        g->input.secondary=0;
        g->transient=0;
        if ((int32_t)++g->frames>0) {
            g->last=svc->ticks();
            int32_t elapsed=(int32_t)(g->last-g->previous);
            /* For a zero interval keep the last usable rate. */
            if (elapsed>0) g->input.rate=(int32_t)((double)g->frames*1000.0/elapsed);
            g->frames=0;
            g->previous=svc->ticks();
        }
    }
    if (g->screen) memset(g->screen,0,640*480);
    svc->black_palette();
    svc->present();
}
