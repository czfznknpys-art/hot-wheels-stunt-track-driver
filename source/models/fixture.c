#include "models.h"
#include <string.h>

static ModelBank bank;
static Scene scene;

static Asset fetch(void *context,const char *name)
{
    Asset *files=context;
    if(!strcmp(name,"test.BMP")) return files[0];
    if(!strcmp(name,"test.MMD")) return files[1];
    if(!strcmp(name,"test.SHR")) return files[2];
    return (Asset){0};
}
Model *load_fixture(Asset bmp,Asset mmd,Asset shared)
{
    Asset files[]={bmp,mmd,shared};
    models_clear(&bank);
    memset(&scene,0,sizeof scene);
    scene.width=640;
    scene.height=480;
    scene_focal(&scene,300);
    if(model_load(&bank,"test.MMD",fetch,files)!=0) return NULL;
    return bank.slots;
}
Scene *get_scene(void){ return &scene; }
void render_fixture(int cull){
    scene_clear(&scene);
    scene.culling=cull;
    scene_render(&scene,&bank,0);
}
void release_fixture(void){models_clear(&bank);}
static uint8_t pixels[640*480];
static uint8_t shade[256];
static ModelSurface target={&bank,pixels,640,480,0};
uint8_t *reset_pixels(void)
{
    memset(pixels,29,sizeof pixels);
    for(int i=0;i<256;i++) shade[i]=(uint8_t)(i*17+3);
    return pixels;
}
void draw_face(Face *f,int textured,int treatment)
{
    if(textured) textured_draw(f,raster_face,&target,treatment?shade:NULL,treatment==2);
    else solid_draw(f,raster_face,&target,treatment?shade:NULL,treatment==2);
}
void draw_fixture(void)
{
    uint8_t rows[4096];
    for(int i=0;i<16;i++) memcpy(rows+i*256,shade,256);
    scene_draw(&scene,rows,raster_face,&target);
}
