#ifndef STUNT_MENU_H
#define STUNT_MENU_H
#include <stdint.h>
typedef struct {
    uint32_t value, index, changed;
    char path[256];
} SoundSelection;
int select_sound(SoundSelection *, unsigned index, int reduced);

typedef struct {
    const uint32_t *frames;
    int32_t x,y;
    uint32_t frame,kind,action;
} MenuObject;
typedef struct {
    uint32_t dragged,drag_active,drag_frame,pending,pressed;
    float mouse_x,mouse_y;
} MenuSelection;
typedef void (*DrawSprite)(int x,int y,unsigned flags,uint32_t frame);
void draw_menu_objects(const MenuObject *,unsigned,const MenuSelection *,DrawSprite);
#endif
