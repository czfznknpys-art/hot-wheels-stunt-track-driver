#ifndef RECOVER_RENDER_H
#define RECOVER_RENDER_H
#include "../../models/models.h"

typedef struct {
    Scene scene;
    ModelBank bank;
    uint8_t *screen,*end,*atlas,*scratch,*shades;
    unsigned owned,mode,tile,atlas_size;
} Renderer;
void renderer_init(Renderer *);
void renderer_shutdown(Renderer *);
int render_tile(Renderer *,unsigned,int,int,int,int,int);
int build_panels(ModelBank *,float,float,float,float,float,float,float,uint8_t *,unsigned,int);
#endif
