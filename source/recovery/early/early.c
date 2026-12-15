/* English STUNT.EXE. Explicit state replaces the Watcom register interface. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t Pixel;
typedef struct { int left, right, top, bottom; } Bounds;
typedef struct { Pixel *pixels; int w,h,x,y; Bounds clip; } Canvas;

void early_clip(Canvas *c,int left,int right,int top,int bottom) {
    c->clip=(Bounds){left,right,top,bottom};
}

void early_pixel(Canvas *c,int x,int y,Pixel p) {
    x-=c->x;
    y-=c->y;
    if (x>=0 && x<c->w && y>=0 && y<c->h) c->pixels[y*c->w+x]=p;
}

/* 41028e consumes only complete groups. High halves of the two OR accumulators
   survive until the next scanline, even when the source bytes change. */
void early_expand(Pixel *dst,const Pixel *src,int pitch,Bounds b,int x,int y,int w,int h) {
    w*=2;
    h*=2;
    if (x>b.right || y>b.bottom || x+w<=b.left || y+h<=b.top) return;
    int left=x<b.left ? b.left-x : 0;
    int top=y<b.top ? b.top-y : 0;
    int width=(x+w>b.right+1 ? b.right+1-x : w)-left;
    int height=(y+h>b.bottom+1 ? b.bottom+1-y : h)-top;
    int si=top*w+left, di=(y+top)*pitch+x+left;
    for (int row=0;row<height;row++) {
        Pixel a=0,b2=0;
        for (int group=0;group<width/4;group++) {
            a|=src[si+1];
            b2|=src[si+3];
            dst[di]=dst[di+1]=src[si];
            dst[di+2]=dst[di+3]=a;
            dst[di+4]=dst[di+5]=src[si+2];
            dst[di+6]=dst[di+7]=b2;
            si+=4;
            di+=8;
        }
        si+=w-width;
        di+=2*(pitch-width);
    }
}

void early_overlay(Pixel *dst,const Pixel *src,const Pixel *rgb,int small,int pitch) {
    int columns=small ? pitch : 320;
    int rows=small ? 241 : 240; /* low-resolution loop uses an inclusive bound */
    for (int y=0;y<rows;y++) {
        Pixel *row=dst+y*(small ? pitch : 1280);
        for (int x=0;x<columns;x++) {
            Pixel p=src[400*y+x];
            if (!(rgb[p*3] | rgb[p*3+1] | rgb[p*3+2])) continue;
            if (small) row[x]=p;
            else row[2*x]=row[2*x+1]=p;
        }
        if (!small) memcpy(row+640,row,640);
    }
}

typedef struct { char name[16]; void **frames; int count; } Sheet;
typedef struct { Sheet *sheet; int count,font; } Catalog;
int early_find(const Catalog *cat,const char *name) {
    for (int i=0;i<cat->count;i++)
        if (!strncmp(name,cat->sheet[i].name,16)) return i;
    return 0;
}
int early_load(Catalog *cat,const char *path,void **(*read_sheet)(const char *,int *)) {
    for (int i=0;i<cat->count;i++) free(cat->sheet[i].frames);
    free(cat->sheet);
    *cat=(Catalog){0};
    FILE *fp=fopen(path,"r");
    if (!fp) return 0;
    char name[64],file[128];
    int n=0;
    while (fscanf(fp,"%63s %127s",name,file)==2) n++;
    rewind(fp);
    cat->sheet=calloc(n,sizeof(Sheet));
    if (cat->sheet) {
        while (cat->count<n && fscanf(fp,"%63s %127s",name,file)==2) {
            Sheet *s=&cat->sheet[cat->count];
            s->frames=read_sheet(file,&s->count);
            if (!s->frames) break;
            memcpy(s->name,name,strlen(name)>15 ? 15 : strlen(name));
            cat->count++;
        }
        cat->font=early_find(cat,"font");
    }
    fclose(fp);
    return cat->sheet && cat->count==n;
}
int early_invalid(const Catalog *cat,int sheet,int frame) {
    return sheet<0 || sheet>=cat->count || frame<0 || frame>=cat->sheet[sheet].count;
}
typedef void (*Blit)(Pixel *dest,int x,int y,int flags,void *frame,int alternate,int extra);
typedef enum { SCREEN, TARGET, WORLD, ALT_SCREEN, ALT_WORLD, ALT_ZERO } DrawStyle;

void early_draw(const Catalog *cat,const Canvas *c,DrawStyle style,int sheet,int frame,
                int x,int y,int flags,int extra,Pixel *target,Blit blit) {
    if (!cat->count) return;
    if (early_invalid(cat,sheet,frame)) sheet=frame=0;
    if (style==WORLD || style==ALT_WORLD || style==ALT_ZERO) {
        x-=c->x;
        y-=c->y;
    }
    int alt=style>=ALT_SCREEN;
    blit(style==TARGET ? target : c->pixels,x,y,flags,cat->sheet[sheet].frames[frame],
         alt,alt && style!=ALT_ZERO ? extra : 0);
}

typedef struct { void **frames; Pixel *dest; Blit blit; int small; } Layer;
void early_stamp(Layer l,int n,int x,int y) {
    if (l.small) { x/=2; y/=2; }
    if (l.frames) l.blit(l.dest,x,y,15,l.frames[n],0,0);
}
void early_sign(Layer l,int stage,int enabled,int pose,int y_fixed) {
    if (stage!=1 || !enabled || l.small || (pose!=1 && pose!=3)) return;
    int y=y_fixed>>8;
    early_stamp(l,0,pose==1 ? 144 : 142,y-(pose==1 ? 290 : 277));
    early_stamp(l,pose,230,y-50);
    early_stamp(l,pose+1,pose==1 ? 427 : 434,y-50);
}
typedef struct { int x,y,frame,base_x,base_frame,reserved[3]; } Cue;
int early_animate(Layer l,const Cue *table,int current,int tick,int offset) {
    const Cue *p=&table[current+1];
    if (p->base_x<0) return 0;
    early_stamp(l,p->base_frame,p->base_x,130);
    if (p->x>0) {
        early_stamp(l,8+(tick&7),p->x,p->y);
        early_stamp(l,p->frame+offset,p->x,p->y);
    }
    if (p->base_frame==4) early_stamp(l,5,p->base_x,130);
    return current+1;
}

void early_digits(int ms,int out[3]) {
    int s=ms/1000;
    if (s>599) s=599;
    out[0]=s%10;
    out[1]=(s%60)/10;
    out[2]=s/60;
}
typedef struct { int angle[3],x,y,z; Bounds limits; } Camera;
static int scaled(float value) { return (int)(value*(7456.f/256.f)); }

Bounds early_bounds(const Pixel *model) {
    int count;
    memcpy(&count,model,4);
    float left=2000000,top=2000000,right=0,bottom=0;
    for (int i=0;i<count;i++) {
        const Pixel *p=model+i*128;
        for (int j=0;j<(p[4]&7);j++) {
            float x,z;
            memcpy(&x,p+72+j*4,4);
            memcpy(&z,p+104+j*4,4);
            if (x<left) left=x;
            if (x>right) right=x;
            if (z<top) top=z;
            if (z>bottom) bottom=z;
        }
    }
    return (Bounds){scaled(left+12)*128,scaled(right-12)*128,
                    scaled(top+12)*128,scaled(bottom-12)*128};
}
void early_camera(Camera *c,const Pixel *model) {
    *c=(Camera){{0,1024,0},scaled(30)*128,scaled(-18.85f),scaled(-30)*128,
                early_bounds(model)};
}
void early_clamp(Camera *c) {
    if (c->x>c->limits.right) c->x=c->limits.right;
    if (c->x<c->limits.left) c->x=c->limits.left;
    if (c->z>c->limits.bottom) c->z=c->limits.bottom;
    if (c->z<c->limits.top) c->z=c->limits.top;
}

/* Camera deltas at offsets 12..22 of each 48-byte track record. */
typedef struct {
    int kind,unused[2];
    int16_t angle[3],side,lift,forward;
    int rest[6];
} Motion;
_Static_assert(sizeof(Motion)==48,"DAT motion record");
typedef void (*Project)(int angle,int units,int *dx,int *dz);
void early_move(Camera *c,int saved[3],const Motion *p,Project forward,Project side) {
    for (int i=0;i<3;i++) {
        int a=c->angle[i]+p->angle[i];
        if (p->kind==26) saved[i]=a;
        if (p->kind==27) a=saved[i];
        if (p->kind==24) {
            if (a%1024>512) a+=1024;
            if (a%1024< -512) a-=1024;
            a=a/1024*1024;
        }
        c->angle[i]=a;
    }
    int dx,dz;
    forward(c->angle[1],6*p->forward,&dx,&dz);
    c->x+=dx;
    c->z+=dz;
    side(c->angle[1],p->side,&dx,&dz);
    c->x+=dx;
    c->z+=dz;
    c->y+=p->lift;
    early_clamp(c);
}

typedef enum { AUDIO, PUMP, HIDE, EFFECT, READ, PALETTE, UPDATE, DRAW, INPUT } Event;
typedef struct {
    int course,frame,count,visible,playing,done,stop,quit,ready;
    int speed,vertical,depth,audio;
    uint32_t time;
    const Motion *track;
    int (*event)(Event,int);
    uint32_t (*ticks)(void);
} Ending;
uint32_t early_ticks(Ending *e) { return e->ticks(); }

void early_play(Ending *e) {
    uint32_t due=early_ticks(e)+30;
    int last=0;
    do {
        e->audio=e->event(AUDIO,0);
        if ((int32_t)early_ticks(e)>(int32_t)due) {
            e->time=early_ticks(e);
            due=e->time+25;
            e->event(PUMP,0);
            e->count++;
            if (e->track[e->frame].kind==22) {
                e->visible=0;
                e->event(HIDE,0);
                e->event(EFFECT,54);
            }
            if (e->track[e->frame].kind==21) e->vertical=40;
            if (e->event(READ,e->frame)) {
                e->event(PALETTE,0);
                e->audio=e->event(AUDIO,0);
            } else last=1;
            e->frame++;
            e->ready=1;
            e->event(UPDATE,1);
            if (e->track[e->frame].kind<0) last=1;
        }
        e->event(DRAW,0);
        e->event(INPUT,0);
    } while (!e->stop && !e->quit && !last);
    early_ticks(e);
}
void early_launch(Ending *e) {
    e->speed=40;
    e->vertical=-2;
    e->depth=-140;
    early_play(e);
}
void early_finish(Ending *e) {
    e->visible=e->playing=1;
    if (e->course==1 || e->course==7 || e->course==4) early_launch(e);
    if (e->course==6) early_launch(e);
    e->done=1;
    e->playing=0;
}

typedef struct {
    FILE *file;
    Pixel *payload;
    uint32_t width,height,frames,position,index,indexed;
} Movie;
void early_close(Movie *m) {
    if (m->file) fclose(m->file);
    free(m->payload);
    m->file=NULL;
    m->payload=NULL;
}
/* Caller owns both display frames in a single slab, with 10000 trailing bytes. */
Pixel *early_open(Movie *m,const char *path,Pixel **other) {
    uint32_t h[4];
    *m=(Movie){0};
    m->file=fopen(path,"rb");
    if (!m->file) return NULL;
    if (fread(h,1,16,m->file)!=16 || !h[1] || !h[2] || h[1]>(UINT32_MAX-10008)/2/h[2]) {
        early_close(m);
        return NULL;
    }
    size_t n=h[1]*h[2];
    m->payload=malloc(n);
    Pixel *frames=m->payload ? malloc(2*n+10000) : NULL;
    if (!frames) { early_close(m); return NULL; }
    m->width=h[1];
    m->height=h[2];
    m->frames=h[3];
    m->position=16;
    *other=frames+n;
    return frames;
}
int early_exists(const char *path) {
    FILE *f=fopen(path,"r");
    if (!f) return 0;
    fclose(f);
    return 1;
}

typedef void (*Release)(void *);
static void drop(void **p,Release release) {
    if (*p) release(*p);
    *p=NULL;
}
typedef struct {
    int enabled,channel,capacity,limit,reserved;
    void *device,**channels,**samples;
    Release release;
} Audio;
int early_service(Audio *a,int (*service)(void)) {
    if (!a->enabled) return 0;
    return 256+(a->channel<0 ? 0 : service());
}
void early_audio_close(Audio *a,void (*stop)(void)) {
    if (!a->enabled || !a->device) return;
    stop();
    if (a->samples)
        for (int i=0;i<128 && i<=a->limit;i++) drop(&a->samples[i],a->release);
    drop(&a->device,a->release);
}
int early_audio_init(Audio *a,int (*start)(void **)) {
    a->enabled=start(&a->device);
    if (!a->enabled) return 0;
    if (!a->channels) {
        a->channels=calloc(32,sizeof(void *));
        if (a->channels) a->capacity=32;
    }
    if (!a->samples) {
        a->samples=calloc(128,sizeof(void *));
        if (a->samples) { a->limit=128; a->reserved=123; }
    }
    return a->enabled;
}
typedef struct { int sample[48][5],count,reserved[2]; } Group;
typedef struct { Group *groups; int capacity,base,last; } Banks;
int early_bank(Banks *b,int enabled,const char *path,void (*load)(const char *,int,int)) {
    if (!enabled) return 0;
    FILE *fp=fopen(path,"rb");
    uint32_t n=0,offset[1024];
    if (fp) {
        if (fseek(fp,124,SEEK_SET) || fread(&n,4,1,fp)!=1 || n>1024 ||
            fread(offset,4,n,fp)!=n) { fclose(fp); return 0; }
        for (uint32_t i=0;i<n;i++) {
            char id[5]={0};
            if (fseek(fp,offset[i]+20,SEEK_SET) || fread(id,1,4,fp)!=4) {
                fclose(fp);
                return 0;
            }
            int variant=id[3]-'0';
            id[3]=0;
            int group=atoi(id);
            if (variant<0 || variant>=48 || group<0 || group>=b->capacity) {
                fclose(fp);
                return 0;
            }
            b->groups[group].sample[variant][0]=b->base+i;
            b->groups[group].count=variant+1;
            b->last=group;
        }
        fclose(fp);
    }
    load(path,b->base,n);
    b->base+=n;
    return 1;
}

typedef enum { LOG_ERROR, MESSAGE, CURSOR, TIMER, DESTROY, TERMINATE } Notice;

/* DirectDraw 1 DDSURFACEDESC. Keep the unused fields zero and retain the
   original 32-bit field layout when the host has 64-bit pointers. */
typedef struct {
    uint32_t size,flags,height,width,pitch,back_buffers;
    uint32_t unused[20],caps;
} SurfaceRequest;
_Static_assert(sizeof(SurfaceRequest)==108,"DirectDraw descriptor size");
typedef struct {
    Canvas screen;
    void *palette,*front,*draw,*draw2,*back;
    int w,h,hidden,timer,window;
    Release release;
    void (*notice)(Notice,const char *);
    int (*create)(int driver,void **draw);
    int (*query)(void *draw,const uint8_t iid[16],void **draw2);
    int (*cooperative)(void *draw,int window,int flags);
    int (*basic_mode)(void *draw,int w,int h,int bits);
    int (*extended_mode)(void *draw2,int w,int h,int bits,int refresh,int flags);
    int (*surface)(void *draw,const SurfaceRequest *request,void **front);
    int (*attached)(void *front,int caps,void **back);
    void (*add_ref)(void *front);
    void (*discard)(void *pixels);
    void *(*allocate)(size_t bytes);
} Display;
void early_release(Display *d) {
    if (!d->draw) return;
    drop(&d->palette,d->release);
    drop(&d->front,d->release);
    drop(&d->draw,d->release);
    drop(&d->draw2,d->release);
}
void early_shutdown(Display *d) {
    if (d->hidden) d->notice(CURSOR,NULL);
    early_release(d);
    if (d->window) {
        if (d->timer) d->notice(TIMER,NULL);
        d->notice(DESTROY,NULL);
    }
}
void early_error(Display *d,const char *message) {
    d->notice(LOG_ERROR,message);
    d->notice(MESSAGE,message);
    early_shutdown(d);
    d->notice(TERMINATE,NULL);
}
int early_acquire(Display *d,int emulate) {
    static const uint8_t draw2_iid[16]={
        0xe0,0xf3,0xa6,0xb3,0x43,0x2b,0xcf,0x11,
        0xa2,0xde,0x00,0xaa,0x00,0xb9,0x33,0x56
    };
    void *draw=NULL,*draw2=NULL;
    int status=d->create(emulate ? 2 : 0,&draw);
    if (!status) d->query(draw,draw2_iid,&draw2);
    /* The original assumes a usable object after DirectDrawCreate. */
    if (!draw || d->cooperative(draw,d->window,0x51)) {
        early_error(d,"Couldn't set coop");
        return 0;
    }
    d->draw=draw;
    d->draw2=draw2;
    return 1;
}

int early_mode(Display *d,int w,int h) {
    if (d->w==w && d->h==h) return 1;
    /* Only 240-line modes retry. Every attempt reacquires both interfaces,
       including the two consecutive default-driver requests. */
    const struct { int emulate,extended; } attempts[]={
        {w<=320,h<480},{0,1},{0,0},{1,1}
    };
    int status=1;
    for (int i=0;i<(h==240 ? 4 : 1);i++) {
        early_release(d);
        if (!early_acquire(d,attempts[i].emulate)) return 0;
        if (attempts[i].extended)
            status=d->extended_mode(d->draw2,w,h,8,0,1);
        else status=d->basic_mode(d->draw,w,h,8);
        if (!status) break;
    }
    if (status) {
        early_error(d,"Can't Init Graphic Card. Consult Readme or reinstall DirectX 6.0");
        return 0;
    }
    d->screen.w=d->w=w;
    d->h=h;
    d->screen.h=h<240 ? 240 : h;
    early_clip(&d->screen,0,w-1,0,d->screen.h-1);
    SurfaceRequest desc={.size=sizeof desc,.flags=1,.caps=0x200};
    if (h!=480) {
        desc.flags=0x21;
        desc.caps=0x218;
        desc.back_buffers=1;
    }
    if (d->surface(d->draw,&desc,&d->front)) {
        early_error(d,"fail in create surface");
        return 0;
    }
    if (h!=480 && d->attached(d->front,4,&d->back) && d->h==480) {
        /* The mode global is read again after GetAttachedSurface. */
        d->add_ref(d->front);
        d->back=d->front;
    }
    if (d->screen.pixels) {
        d->discard(d->screen.pixels);
        d->screen.pixels=NULL;
    }
    d->screen.pixels=d->allocate(640*480);
    return 1;
}
int early_duplicate(unsigned (*create_mutex)(const char *)) {
    return create_mutex("SLE")==183;
}

#include "../../mathlib/mathlib.h"

/* 004180d4. Handles and model indices are host scene indices. The callbacks
   represent calls outside this renderer and may update the shared race state. */
typedef enum {
    PREPARE_PALETTE, SHADE_PALETTE, COPY_JAM, SPARKS, ANIMATION, DASHBOARD, PRESENT
} RenderStage;
typedef struct FrameView FrameView;
struct FrameView {
    Camera camera;
    int saved[3];
    int last,rebuild,previous_rate,initialized;
    int backdrop,background_enabled,extras,visible,flip,small;
    int frame,length,lane,pitch,speed,speed_step,rate;
    int orientation[3],position[2][3];
    int car,shadow,extra_left,extra_right,background,car_model;
    const Motion *motion;
    const Pixel *geometry,*jam,*rgb,*shade;
    Pixel *pixels;
    Scene *scene;
    ModelBank *models;
    float (*rotated)[3];
    void (*service)(FrameView *,RenderStage);
};

static void reset_view(FrameView *v) {
    instance_rate(&v->scene->objects[v->car],0,v->scene->tick);
    v->rate=v->previous_rate=0;
    v->last=65535;
    v->rebuild=1;
}

static void update_backdrop(FrameView *v) {
    if (!v->rebuild && (v->frame==v->last || v->frame>=v->length-1)) return;
    Camera *cam=&v->camera;
    if (v->rebuild) {
        early_camera(cam,v->geometry);
        for (int i=0;i<v->frame;i++)
            early_move(cam,v->saved,&v->motion[i],quarter_offset,half_offset);
        v->rebuild=0;
    }
    v->last=v->frame;
    early_move(cam,v->saved,&v->motion[v->frame],quarter_offset,half_offset);
    if (v->background_enabled) {
        Instance *sky=&v->scene->objects[v->background];
        instance_angles(sky,cam->angle[0]+130,cam->angle[1],cam->angle[2]);
        instance_position(sky,320,0,0);
        instance_offset(sky,cam->x/128,cam->y,cam->z/128);
        instance_scale(sky,7200);
    }
}

static void place_car(FrameView *v) {
    Scene *s=v->scene;
    Instance *car=&s->objects[v->car],*shadow=&s->objects[v->shadow];
    const int *p=v->position[0],*q=v->position[1];
    int speed=v->speed_step*32,bank=v->orientation[0];
    int roll=v->orientation[2]-speed/100;
    instance_model(car,v->car_model);
    instance_position(car,p[0],p[1]+30,p[2]);
    instance_position(shadow,q[0],q[1]+31,q[2]);
    instance_set_angles(car,bank ? bank : 100,v->orientation[1]-speed,roll);
    instance_set_angles(shadow,bank ? 1000-bank : 900,-speed,v->orientation[2]);
    if (v->backdrop && v->extras) {
        Instance *left=&s->objects[v->extra_left],*right=&s->objects[v->extra_right];
        instance_position(left,p[0],p[1],p[2]);
        instance_position(right,p[0],p[1],p[2]);
        instance_set_angles(left,30-bank,10-speed,roll);
        instance_set_angles(right,30-bank,-10-speed,roll);
    }
    instance_scale(shadow,-48-(q[1]-p[1])/4);
    if (v->rate!=v->previous_rate) {
        instance_rate(car,v->rate>0 ? 30 : 0,s->tick);
        v->previous_rate=v->rate;
    }
}

void early_render(FrameView *v) {
    Scene *s=v->scene;
    v->speed_step=v->speed>>5;
    s->width=v->small ? 320 : 640;
    s->height=v->small ? 240 : 480;
    ModelSurface target={v->models,v->pixels,s->width,s->height,0};
    if (v->initialized==-1) {
        reset_view(v);
        v->initialized=1;
    }
    if (!v->initialized) {
        if (v->backdrop==1) {
            reset_view(v);
            v->service(v,PREPARE_PALETTE);
            v->service(v,SHADE_PALETTE);
            early_camera(&v->camera,v->geometry);
        }
        v->initialized=1;
    }
    s->culling=-1;
    if (v->backdrop) {
        update_backdrop(v);
        memset(v->pixels,0,640*480);
        int focal=s->focal;
        scene_focal(s,320);
        scene_render(s,v->models,1);
        scene_focal(s,focal);
        scene_draw(s,v->shade,raster_face,&target);
        early_overlay(v->pixels,v->jam+v->lane,v->rgb,v->small,v->pitch);
    } else v->service(v,COPY_JAM);
    v->service(v,SPARKS);
    v->service(v,ANIMATION);
    place_car(v);
    if (v->visible>0) {
        scene_render(s,v->models,0);
        scene_draw(s,v->shade,raster_face,&target);
        v->rotated=instance_rotated(&s->objects[v->car]);
    }
    v->service(v,DASHBOARD);
    if (v->flip) v->service(v,PRESENT);
}
