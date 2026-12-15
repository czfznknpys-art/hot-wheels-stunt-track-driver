#include "models.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

_Static_assert(sizeof(Face)==128 && offsetof(Face,xyz)==68,"face layout");
_Static_assert(sizeof(Polygon)==152 && sizeof(Instance)==128,"scene layout");
static unsigned word(const uint8_t *b) {return b[0]+256u*b[1];}
static uint32_t dword(const uint8_t *b) {return word(b)|((uint32_t)word(b+2)<<16);}

void model_release(ModelBank *bank,unsigned i)
{
    if(i>=256) return;
    Model *m=bank->slots+i;
    free(m->faces);
    free(m->pixels);
    free(m->palette);
    free(m->shared);
    /* 430b34 leaves the texture length entry untouched. */
    *m=(Model){.bytes=m->bytes};
}

void models_clear(ModelBank *bank)
{
    for(unsigned i=0;i<256;i++) model_release(bank,i);
}

Face *model_geometry(Model *m){return m->faces;}
uint8_t *model_shared(Model *m){return m->shared;}
uint8_t *model_palette(Model *m){return m->palette;}
uint8_t *model_pixels(Model *m){return m->pixels;}
uint32_t model_bytes(Model *m){return m->bytes;}

int model_load(ModelBank *bank,const char *path,Fetch fetch,void *context)
{
    char name[256];
    size_t len=0;
    while((unsigned char)path[len]>32 && (len<2 || path[len]!='.')) {
        if(len==251) return -1;
        name[len]=path[len];
        ++len;
    }
    memcpy(name+len,".BMP",5);
    Asset bmp=fetch(context,name);
    memcpy(name+len,".MMD",5);
    Asset mmd=fetch(context,name);
    if(!bmp.data || !mmd.data || bmp.size<54 || mmd.size<8) return -1;
    unsigned i=0;
    while(i<256 && bank->slots[i].faces) ++i;
    if(i==256) return -1;
    Model *m=bank->slots+i;
    uint32_t n=dword(mmd.data), h=dword(bmp.data+22);
    if(!n || n>(mmd.size-8)/128 || !h || h>UINT32_MAX/256 || h>bmp.size/256) return -1;
    m->faces=calloc(n,sizeof(Face));
    m->palette=malloc(768);
    m->pixels=malloc(h*256);
    ModelFace *vertices=calloc(n,sizeof(ModelFace));
    ImageSize size;
    if(!m->faces || !m->palette || !m->pixels || !vertices) goto fail;
    if(!texture_bmp(bmp,m->pixels,h*256,&size) ||
       !texture_palette(bmp,m->palette) || !model_faces(mmd,vertices,n,&m->count)) goto fail;
    m->bytes=h*256;
    for(unsigned j=0;j<n;++j) {
        const uint8_t *p=mmd.data+4+128*(size_t)j;
        Face *f=m->faces+j;
        if((p[0]&7)>4) goto fail;
        f->flags=p[0];
        f->color=p[1];
        memcpy(f->original,vertices[j].original,24);
        memcpy(f->current,vertices[j].current,24);
        for(unsigned k=0;k<8;k++) f->uv[k/4][k%4]=word(p+50+k*2);
        f->frame=p[66];
        f->frames=p[67];
        for(unsigned k=0;k<12;k++) {
            uint32_t bits=dword(p+68+k*4);
            memcpy(&f->xyz[k/4][k%4],&bits,4);
        }
        memcpy(f->extra,p+116,8);
        f->texture=i;
    }
    memcpy(name+len,".SHR",5);
    Asset shr=fetch(context,name);
    if(shr.data && shr.size) {
        m->shared=malloc(shr.size);
        if(!m->shared) goto fail;
        memcpy(m->shared,shr.data,shr.size);
        m->shared_size=shr.size;
    }
    free(vertices);
    return (int)i;
fail:
    free(vertices);
    model_release(bank,i);
    return -2;
}

void axis_rotation(Matrix *out,int axis,int angle)
{
    if(axis<0 || axis>2) return;
    int phase=angle%4096;
    if(angle<0) phase+=4096;
    float a=(float)(phase*0.001533980787841797);
    float c=(float)cos(a),s=(float)sin(a);
    int j=(axis+1)%3,k=(axis+2)%3;
    *out=(Matrix){{0}};
    out->v[axis*4]=1;
    out->v[j*4]=out->v[k*4]=c;
    out->v[j*3+k]=s;
    out->v[k*3+j]=-s;
}

void matrix_product(Matrix *out,const Matrix *a,const Matrix *b)
{
    Matrix temp;
    for(int i=0;i<9;i++) {
        const float *row=a->v+i/3*3,*col=b->v+i%3;
        temp.v[i]=(float)((double)row[2]*col[6]+(double)row[0]*col[0]+(double)row[1]*col[3]);
    }
    *out=temp;
}
void matrix_append(Matrix *a,const Matrix *b){matrix_product(a,a,b);}
void matrix_copy(const Matrix *a,Matrix *b){*b=*a;}
void matrix_transform(const Matrix *m,float v[3])
{
    double x=v[0],y=v[1],z=v[2];
    for(int j=0;j<3;j++) {
        const float *r=m->v+3*j;
        v[j]=(float)(x*r[0]+(y*r[1]+z*r[2]));
    }
}
void vector_scale(int scale,float *x,float *y,float *z)
{
    double factor=(float)scale/256.0;
    if(x) *x=(float)(*x*factor);
    if(y) *y=(float)(*y*factor);
    if(z) *z=(float)(*z*factor);
}
void scene_focal(Scene *s,int focal){s->focal=focal;}
void project(int focal,float v[3])
{
    for(int k=0;k<2;k++) {
        v[k]=(float)((double)focal*v[k]);
        if(v[2]>1) v[k]/=v[2];
    }
}

void instance_reset(Scene *s,unsigned index)
{
    if(index>=10) return;
    Instance *obj=s->objects+index;
    memset(obj,0,offsetof(Instance,rotated));
    obj->basis[0][2]=256;
    obj->basis[1][1]=-256;
    obj->order=obj->shared=0;
    obj->tick=s->tick;
}

int instance_add(Scene *s,unsigned model,float x,float y,float z,int scale)
{
    for(int i=0;i<10;i++) if(!s->objects[i].active) {
        instance_reset(s,i);
        Instance *o=&s->objects[i];
        o->active=1;
        o->model=model;
        o->position[0]=x;
        o->position[1]=y;
        o->position[2]=z;
        o->scale=scale;
        return i;
    }
    return -1;
}

void instance_rate(Instance *o,int rate,uint32_t tick)
{
    o->interval=rate>=30?1:rate?30/rate:0;
    o->tick=tick;
}
void instance_angles(Instance *o,int x,int y,int z)
{
    if(x!=-4096) o->angles[0]=x;
    if(y!=-4096) o->angles[1]=y;
    if(z!=-4096) o->angles[2]=z;
}
void instance_set_angles(Instance *o,int x,int y,int z)
{
    o->angles[0]=x;
    o->angles[1]=y;
    o->angles[2]=z;
}
static void update(float v[3],float x,float y,float z)
{
    if(x!=-1) v[0]=x;
    if(y!=-1) v[1]=y;
    if(z!=-1) v[2]=z;
}
void instance_position(Instance *o,float x,float y,float z){update(o->position,x,y,z);}
void instance_offset(Instance *o,float x,float y,float z){update(o->offset,x,y,z);}
void instance_light(Instance *o,int x){o->light=x<0?0:x>255?255:x;}
void instance_shade(Instance *o,int x){o->shade=x< -8?-8:x>7?7:x;}
void instance_mode(Instance *o,int x){o->mode=x!=0;}
void instance_scale(Instance *o,int x){o->scale=x;}
void instance_group(Instance *o,int x){o->group=x;}
void instance_model(Instance *o,unsigned x){o->model=x;}
void instance_pitch(Instance *o,int x){o->angles[0]=(int32_t)((uint32_t)o->angles[0]+x);}
void instance_yaw(Instance *o,int x){o->angles[1]=(int32_t)((uint32_t)o->angles[1]+x);}
void instance_roll(Instance *o,int x){o->angles[2]=(int32_t)((uint32_t)o->angles[2]+x);}
void scene_clear(Scene *s){s->count=0;}

int polygon_push(Scene *s,Face *f,int light,int shade,int mode,int advance)
{
    if(s->count>=2000 || (f->flags&7)>4) return -1;
    Polygon *p=s->queue+s->count;
    p->face=*f;
    if(f->frames) {
        unsigned frame=f->frame&63,w=f->extra[7]&127,h=f->extra[6]&127;
        if(advance) {
            if(frame+1<f->frames) f->frame=(f->frame&192)|(frame+1);
            else {frame=0; f->frame&=192;}
        }
        if(w) for(int i=0;i<4;i++) {
            p->face.uv[0][i]+=frame%(256/w)*w;
            p->face.uv[1][i]+=frame/(256/w)*h;
        }
    }
    int depth=0;
    for(int i=0;i<(f->flags&7);i++) if(f->current[2][i]>depth) depth=f->current[2][i];
    if(depth>0) {
        p->depth=depth;
        p->light=light;
        p->shade=shade;
        p->mode=mode;
        s->count++;
    }
    return s->count-1;
}

static int16_t clip(float x){return x>32767?32767:x< -32767?-32767:(int16_t)x;}
void scene_render(Scene *s,ModelBank *bank,int group)
{
    s->tick++;
    s->processed=0;
    for(int index=0;index<10;index++) {
        Instance *o=s->objects+index;
        if(!o->active || o->group!=group || o->model>=256) continue;
        Model *model=bank->slots+o->model;
        s->processed++;
        Matrix r[3],m;
        for(int i=0;i<3;i++) axis_rotation(r+i,i,o->angles[i]);
        matrix_copy(r+2,&m);
        matrix_append(&m,r+!o->order);
        matrix_append(&m,r+!!o->order);
        memcpy(o->rotated,o->basis,sizeof o->basis);
        matrix_transform(&m,o->rotated[0]);
        matrix_transform(&m,o->rotated[1]);
        int scale=(int32_t)(256u+o->scale);
        float *axis=o->rotated[0];
        vector_scale(scale,axis,axis+1,axis+2);
        int step=o->interval==1;
        if(!step && o->interval && (int32_t)(s->tick-o->tick)>=o->interval) {
            step=1;
            o->tick=s->tick;
        }
        for(unsigned i=0;i<model->count;i++) {
            Face *f=model->faces+i;
            int n=f->flags&7,sx=0,sy=0;
            for(int j=0;j<n;j++) {
                size_t pos=8*(size_t)i+2*j;
                unsigned ref=o->shared && pos+2<=model->shared_size?word(model->shared+pos):65535;
                if(ref!=65535 && ref/4<model->count) {
                    for(int k=0;k<3;k++) f->current[k][j]=model->faces[ref/4].current[k][ref%4];
                } else {
                    float v[3]={f->xyz[0][j],f->xyz[1][j],f->xyz[2][j]};
                    vector_scale(scale,v,v+1,v+2);
                    for(int k=0;k<3;k++) v[k]+=o->offset[k];
                    matrix_transform(&m,v);
                    v[2]+=o->position[2];
                    project(s->focal,v);
                    f->current[0][j]=clip(v[0]+o->position[0]);
                    f->current[1][j]=clip(v[1]+o->position[1]);
                    f->current[2][j]=(int16_t)(int32_t)(v[2]*2);
                }
                sx+=f->current[0][j];
                sy+=f->current[1][j];
            }
            if(n && (abs(sx/n)>s->width*2 || abs(sy/n)>s->height*2)) continue;
            int16_t *x=f->current[0],*y=f->current[1];
            int32_t area=(int32_t)((uint32_t)x[0]*(y[1]-y[2])+
                (uint32_t)x[1]*(y[2]-y[0])+(uint32_t)x[2]*(y[0]-y[1]));
            if((s->culling>0 && area<=0)||(s->culling<0 && area>0)) continue;
            polygon_push(s,f,o->light,o->shade,o->mode,step);
        }
    }
}

void instances_clear(Scene *s)
{
    for(unsigned i=0;i<10;i++) {
        instance_reset(s,i);
        s->objects[i].tick=0;
    }
}

void scene_sort(Scene *s,int32_t heads[2048])
{
    for(int i=0;i<2048;i++) heads[i]=-1;
    for(int i=s->count-1;i>=0;i--) {
        Polygon *p=s->queue+i;
        int bucket=p->depth<0?0:p->depth>2047?2047:p->depth;
        p->next=heads[bucket];
        heads[bucket]=i;
    }
}

void textured_draw(const Face *f,Raster emit,void *ctx,const uint8_t *shade,int mode)
{
    int n=f->flags&7;
    if(n==3 || n==4) emit(ctx,f,1,shade,mode);
}

void solid_draw(const Face *f,Raster emit,void *ctx,const uint8_t *shade,int mode)
{
    if((f->flags&7)==3) {
        emit(ctx,f,0,shade,mode);
        return;
    }
    Face t=*f;
    t.flags=(t.flags&120)|3;
    emit(ctx,&t,0,shade,mode);
    /* 0042f3af splits along the 0-2 diagonal, retaining vertex zero. */
    for(int i=0;i<3;i++) {
        t.current[i][1]=f->current[i][2];
        t.current[i][2]=f->current[i][3];
    }
    emit(ctx,&t,0,shade,mode);
}

void scene_draw(Scene *s,const uint8_t *table,Raster emit,void *ctx)
{
    int32_t heads[2048];
    scene_sort(s,heads);
    for(int d=2047;d>=0;--d) {
        for(int i=heads[d];i>=0;i=s->queue[i].next) {
            Polygon *p=s->queue+i;
            const uint8_t *shade=table && p->shade && p->shade>=-8 && p->shade<=7 ?
                table+256*(p->shade+8):NULL;
            int mode=shade && p->mode;
            if(p->light) p->face.color=(uint8_t)p->light;
            if(p->face.color>=253) textured_draw(&p->face,emit,ctx,shade,mode);
            else if(p->face.color) solid_draw(&p->face,emit,ctx,shade,mode);
        }
    }
    scene_clear(s);
}
