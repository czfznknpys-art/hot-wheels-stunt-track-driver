#include "render.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

void renderer_init(Renderer *r)
{
    for (unsigned i=0;i<10;i++) r->scene.objects[i].active=0;
    for (unsigned i=0;i<256;i++) {
        Model *m=r->bank.slots+i;
        m->faces=NULL;
        m->palette=m->pixels=m->shared=NULL;
        m->shared_size=0;
        m->count=0;
    }
    r->scene.focal=400;
    r->scene.count=0;
    r->atlas=r->scratch=r->shades=r->screen=r->end=NULL;
    r->owned=r->mode=0;
}

void renderer_shutdown(Renderer *r)
{
    if (r->screen && r->owned) {
        free(r->screen);
        r->screen=NULL;
        r->owned=0;
    }
    for (unsigned i=0;i<256;i++) {
        Model *m=r->bank.slots+i;
        if (m->pixels==r->atlas) m->pixels=NULL;
        model_release(&r->bank,i);
    }
    free(r->scratch);
    free(r->atlas);
    r->scratch=r->atlas=NULL;
}

static int vacant(ModelBank *bank)
{
    for (int i=0;i<256;i++)
        if (!bank->slots[i].faces) return i;
    return -1;
}

static Face *polygon(Model *m,int n,const float *vertices)
{
    Face *f=&m->faces[m->count++];
    f->flags=n;
    f->color=1;
    for (int k=0;k<n;k++) {
        for (int axis=0;axis<3;axis++) {
            float v=*vertices++;
            f->xyz[axis][k]=v;
            f->original[axis][k]=(int16_t)v;
        }
    }
    return f;
}

static void texture(Face *f,unsigned index,int bottom,int u0,int u1,int u2,int u3,
                    int v0,int v1,int v2,int v3)
{
    f->color=255;
    f->texture=index;
    uint16_t uv[2][4]={{u0,u1,u2,u3},{v0,v1,v2,v3}};
    uint16_t extent[4]={256,bottom,256,0};
    memcpy(f->uv,uv,sizeof uv);
    memcpy(f->extra,extent,sizeof extent);
}

/* Offscreen rendering keeps the live scene intact, including its sort queue. */
int render_tile(Renderer *r,unsigned source,int scale,int pitch,int yaw,int roll,int depth)
{
    int index=vacant(&r->bank);
    if (index<0 || source>=256 || !r->bank.slots[source].palette || !r->atlas ||
        r->tile>=r->atlas_size/32768*2) return -1;
    unsigned x=(r->tile%2)*128, y=(r->tile/2)*128;
    Scene *scene=malloc(sizeof *scene);
    uint8_t *buffer=calloc(128,128);
    Face *face=calloc(1,sizeof *face);
    uint8_t *palette=malloc(768);
    if (!scene || !buffer || !face || !palette) {
        free(scene); free(buffer); free(face); free(palette);
        return -1;
    }
    *scene=r->scene;
    instances_clear(scene);
    int id=instance_add(scene,source,64,64,depth,scale);
    instance_angles(&scene->objects[id],pitch,yaw,roll);
    scene->width=scene->height=128;
    scene_clear(scene);
    scene_render(scene,&r->bank,0);
    ModelSurface surface={&r->bank,buffer,128,128,0};
    scene_draw(scene,r->shades,raster_face,&surface);
    for (unsigned row=0;row<128;row++)
        memcpy(r->atlas+(y+row)*256+x,buffer+128*row,128);
    free(buffer);
    free(scene);
    memcpy(palette,r->bank.slots[source].palette,768);
    Model *tile=&r->bank.slots[index];
    *tile=(Model){.faces=face,.pixels=r->atlas,.palette=palette,.bytes=r->atlas_size};
    float points[]={64,-64,0,-64,-64,0,-64,64,0,64,64,0};
    polygon(tile,4,points);
    texture(face,index,y+127,x+127,x,x,x+127,y,y,y+127,y+127);
    r->tile++;
    r->mode=UINT32_MAX;
    return index;
}

/* Texture data, if provided, transfers to the model on success. */
int build_panels(ModelBank *bank,float x,float y,float z,float radius,float base,
                 float layers,float spacing,uint8_t *pixels,unsigned bytes,int height)
{
    int index=vacant(bank);
    if (index<0 || !isfinite(layers) || layers<0 || layers>65535) return -1;
    unsigned levels=(unsigned)ceilf(layers);
    Face *faces=calloc(2+2*levels,sizeof *faces);
    if (!faces) return -1;
    Model *m=&bank->slots[index];
    *m=(Model){.faces=faces,.pixels=pixels,.bytes=bytes};
    for (int i=0;i<2;i++) {
        float inset=i?radius/6:0;
        float l=x-radius+inset, r=x+radius-inset;
        float t=y-radius/2+inset-20, b=y+radius/2-inset-20;
        float d=base+1-i;
        float points[]={r,b,d,r,t,d,l,t,d,l,b,d};
        Face *f=polygon(m,4,points);
        if (pixels) texture(f,index,height,254,254,0,0,2*height-1,height,height,2*height-1);
    }
    for (unsigned i=0;i<levels;i++) {
        float step=i*spacing, half=radius/2;
        for (int side=-1;side<=1;side+=2) {
            float edge=y+side*step*2.25f;
            float points[]={x,y+side*step*0.3f,z,x-side*half,edge,z+base,
                            x+side*half,edge,z+base};
            Face *f=polygon(m,3,points);
            if (pixels) texture(f,index,height,2,254,254,0,height/2,
                                side<0?2:height-2,side<0?height-2:2,0);
        }
        radius*=0.9f;
    }
    return index;
}
