/* Desktop adapter for one active model. Source assets can be released
   as soon as car_load returns. The caller owns the RGBA framebuffer. */
#include "models.h"
#include "live.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char bmp[256],mmd[256];
    Asset image,geometry;
} CarInput;

static ModelBank cars;
static Scene view;
static uint8_t coverage[640*480];
static int current=-1;
static float extent,center[3];

static Asset car_file(void *context,const char *name)
{
    CarInput *src=context;
    if(strcmp(src->bmp,name)==0) return src->image;
    if(strcmp(src->mmd,name)==0) return src->geometry;
    return (Asset){0};
}

int car_load(const char *name,const void *bmp,unsigned bmp_size,
             const void *mmd,unsigned mmd_size)
{
    if(!name || !bmp || !mmd) return 0;
    CarInput data={.image={bmp,bmp_size},.geometry={mmd,mmd_size}};
    /* Match the game's basename convention including relative paths. */
    int n=0;
    while((unsigned char)name[n]>32 && (n<2 || name[n]!='.')) {
        if(n>=251) return 0;
        n++;
    }
    snprintf(data.bmp,sizeof data.bmp,"%.*s.BMP",n,name);
    snprintf(data.mmd,sizeof data.mmd,"%.*s.MMD",n,name);
    int id=model_load(&cars,name,car_file,&data);
    if(id<0) return 0;
    Model *m=cars.slots+id;
    float low[3]={32768,32768,32768},high[3]={-32768,-32768,-32768};
    for(uint32_t i=0;i<m->count;i++) {
        Face *f=m->faces+i;
        for(int k=0;k<3;k++) for(int j=0;j<(f->flags&7);j++) {
            float v=f->xyz[k][j];
            if(v<low[k]) low[k]=v;
            if(v>high[k]) high[k]=v;
        }
    }
    float longest=0;
    for(int k=0;k<3;k++) if(high[k]-low[k]>longest) longest=high[k]-low[k];
    if(longest<=0) {
        model_release(&cars,id);
        return 0;
    }
    if(current>=0) model_release(&cars,(unsigned)current);
    current=id;
    extent=longest;
    for(int k=0;k<3;k++) center[k]=(low[k]+high[k])*0.5f;
    return 1;
}

void car_unload(void)
{
    models_clear(&cars);
    current=-1;
}

static int raster_car(int width,int height,int x,int y,int pitch,
                       int roll,int yaw,float depth,int focal,int recenter)
{
    if(current<0 || width<1 || width>640 || height<1 || height>480 ||
       depth<1) return 0;
    ModelSurface surface={&cars,coverage,width,height,0};
    memset(coverage,0,(size_t)width*height);
    instances_clear(&view);
    scene_clear(&view);
    view.width=width;
    view.height=height;
    view.culling=-1;
    scene_focal(&view,focal);
    int i=instance_add(&view,(unsigned)current,(float)x,(float)y,depth,0);
    Instance *o=view.objects+i;
    instance_set_angles(o,pitch,yaw,roll);
    if(recenter) for(int k=0;k<3;k++) o->offset[k]=-center[k];
    scene_render(&view,&cars,0);
    scene_draw(&view,NULL,raster_face,&surface);
    return 1;
}

/* The indexed surface is valid until the next car render. */
const uint8_t *car_pose_indices(const int pose[6],uint32_t colors[256])
{
    if(!raster_car(640,480,pose[0],pose[1],pose[2],pose[3],pose[4],pose[5],1000,0))
        return NULL;
    const uint8_t *rgb=cars.slots[current].palette;
    colors[0]=0;
    for(int i=1;i<256;i++){
        uint32_t c=0xff000000u;
        for(int k=0;k<3;k++){
            unsigned v=rgb[3*i+k];
            c|=(((v<<2)|(v>>4))&255u)<<(8*k);
        }
        colors[i]=c;
    }
    return coverage;
}

static void render_car(uint8_t *rgba,int width,int height,int x,int y,int pitch,
                       int roll,int yaw,float depth,int focal,int recenter)
{
    if(!rgba || !raster_car(width,height,x,y,pitch,roll,yaw,depth,focal,recenter))return;
    const uint8_t *rgb=cars.slots[current].palette;
    for(int j=0;j<width*height;j++) if(coverage[j]) {
        const uint8_t *color=rgb+3*coverage[j];
        for(int k=0;k<3;k++) rgba[4*j+k]=(uint8_t)((color[k]<<2)|(color[k]>>4));
        rgba[4*j+3]=255;
    }
}

void car_draw(uint8_t *rgba,int width,int height,int x,int y,int pitch,int roll,int yaw,int size)
{
    if(size<1 || size>4096) return;
    render_car(rgba,width,height,x,y,pitch,roll,yaw,3*extent,size*3,1);
}

void car_draw_pose(uint8_t *rgba,const int pose[6])
{
    /* The race sets a 1000-unit lens at 0041ac8c. Object creation at
       0041be2c uses zero scale adjustment and the model's own origin. */
    render_car(rgba,640,480,pose[0],pose[1],pose[2],pose[3],pose[4],pose[5],1000,0);
}
