#include "menu.h"
#include <stdio.h>

/* 0041a920. The meaning of the per-track value at 005f74d0 is provisional. */
int select_sound(SoundSelection *s, unsigned index, int reduced) {
    static const struct {const char *stem; uint32_t value;} tracks[11]={
        {"garg",0x1d00d},{"hous",0x3267e},{"toys",0x29a04},{"atri",0x2cc5b},
        {"atic",0x27001},{"sand",0x2abc4},{"base",0x25053},{"wire",0x2d697},
        {NULL,0},{NULL,0},{"menu",0x1d00d}
    };
    if (index>=11 || !tracks[index].stem) return 0;
    if (s->index!=index) s->changed=1;
    s->index=index;
    s->value=tracks[index].value;
    snprintf(s->path,sizeof s->path,"data\\%s.%s",tracks[index].stem,reduced?"sig":"sag");
    return 1;
}

/* 004214a0. Frame IDs replace original 32-bit pointer values. The caller
   supplies valid sprite arrays and resolves each ID when drawing. */
void draw_menu_objects(const MenuObject *obj,unsigned count,const MenuSelection *s,DrawSprite draw) {
    for (unsigned i=0;i<count;i++) {
        const MenuObject *item=obj+i;
        if (!item->frames || item->kind!=3) continue;
        if (s->drag_active && i==s->dragged) {
            draw((int)s->mouse_x,(int)s->mouse_y,15,item->frames[s->drag_frame]);
        } else {
            int offset=(s->pending && item->action==2 && i==s->pressed)?3:0;
            draw(item->x+offset,item->y+offset,15,item->frames[item->frame]);
        }
    }
}
