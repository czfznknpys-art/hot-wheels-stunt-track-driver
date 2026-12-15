#ifndef STUNT_MODELS_H
#define STUNT_MODELS_H
#include "../assets/assets.h"

typedef struct {
    uint8_t flags, color;
    int16_t original[3][4], current[3][4];
    uint16_t uv[2][4];
    uint8_t frame, frames;
    float xyz[3][4];
    uint8_t extra[8];
    uint32_t texture; /* index into the host bank */
} Face;
typedef struct {
    uint32_t count;
    Face *faces;
    uint8_t *pixels, *palette, *shared;
    size_t shared_size;
    uint32_t bytes;
} Model;
typedef struct {Model slots[256];} ModelBank;
typedef Asset (*Fetch)(void *,const char *);
int model_load(ModelBank *,const char *,Fetch,void *);
void model_release(ModelBank *,unsigned);
void models_clear(ModelBank *);
Face *model_geometry(Model *);
uint8_t *model_shared(Model *);
uint8_t *model_palette(Model *);
uint8_t *model_pixels(Model *);
uint32_t model_bytes(Model *);

typedef struct {
    int32_t active;
    uint32_t model;
    float position[3],offset[3];
    int32_t angles[3],scale,light,shade,mode,group,interval;
    uint32_t tick;
    float basis[2][3], rotated[2][3];
    int32_t order, shared;
} Instance;
typedef struct {
    Face face;
    int32_t unused,depth,next,light,shade,mode;
} Polygon;
typedef struct {
    Instance objects[10];
    int32_t width,height,focal,culling;
    uint32_t tick,processed;
    int32_t count;
    Polygon queue[2000];
} Scene;
typedef struct {float v[9];} Matrix;
void axis_rotation(Matrix *,int,int);
void matrix_product(Matrix *,const Matrix *,const Matrix *);
void matrix_append(Matrix *,const Matrix *);
void matrix_copy(const Matrix *,Matrix *);
void matrix_transform(const Matrix *,float[3]);
void vector_scale(int,float *,float *,float *);
void project(int,float[3]);
void scene_focal(Scene *,int);
int instance_add(Scene *,unsigned,float,float,float,int);
void instance_reset(Scene *,unsigned);
void instance_rate(Instance *,int,uint32_t);
void instance_angles(Instance *,int,int,int);
void instance_set_angles(Instance *,int,int,int);
void instance_position(Instance *,float,float,float);
void instance_offset(Instance *,float,float,float);
void instance_light(Instance *,int);
void instance_shade(Instance *,int);
void instance_mode(Instance *,int);
void instance_scale(Instance *,int);
void instance_group(Instance *,int);
void instance_model(Instance *,unsigned);
void instance_pitch(Instance *,int);
void instance_yaw(Instance *,int);
void instance_roll(Instance *,int);
void scene_clear(Scene *);
int polygon_push(Scene *,Face *,int,int,int,int);
void scene_render(Scene *,ModelBank *,int);
typedef void (*Raster)(void *,const Face *,int textured,const uint8_t *shade,int mode);
void instances_clear(Scene *);
void scene_sort(Scene *,int32_t heads[2048]);
void textured_draw(const Face *,Raster,void *,const uint8_t *,int);
void solid_draw(const Face *,Raster,void *,const uint8_t *,int);
void scene_draw(Scene *,const uint8_t *,Raster,void *);
typedef struct {
    ModelBank *bank;
    uint8_t *pixels;
    int width,height;
    unsigned unsupported;
} ModelSurface;
void raster_face(void *,const Face *,int,const uint8_t *,int);
#endif
