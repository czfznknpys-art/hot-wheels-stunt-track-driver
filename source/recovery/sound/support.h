#ifndef STUNT_RECOVERY_SUPPORT_H
#define STUNT_RECOVERY_SUPPORT_H
#include <stdint.h>
#include <stddef.h>

enum { READABLE=1, WRITABLE=2, PUSHED=4, OWN_BUFFER=8, AT_END=16, IO_ERROR=32, BINARY=64,
       FULL_BUFFER=256, BY_LINE=512, UNBUFFERED=1024, DIRTY=4096 };
typedef struct {
    uint8_t *cursor;
    int count;
    uint8_t *base;
    unsigned flags;
    int handle, capacity;
    int (*read)(int,void *,unsigned);
    int (*write)(int,const void *,unsigned);
    uint8_t fallback;
} BufferedFile;
typedef struct { char *cursor; int count; } FormatOutput;
int stream_refill(BufferedFile *);
int stream_fetch(BufferedFile *);
int stream_get_char(BufferedFile *);
int stream_put_char(int,BufferedFile *);
unsigned stream_read_items(void *,unsigned,unsigned,BufferedFile *);
unsigned stream_write_items(const void *,unsigned,unsigned,BufferedFile *);
int seek_buffer(BufferedFile *,int);
int buffered_position(BufferedFile *,int);
int digit_hex(int);
void temp_name(char *,unsigned,unsigned);
void format_char(FormatOutput *,char);
long binary_size(const char *);
long binary_load(const char *,void *);
int binary_save(const char *,const void *,size_t);

typedef struct {
    uint8_t *base, *end;
    int width, height, owned;
    unsigned mode;
} RenderBuffer;
typedef struct { unsigned used, bytes; uint8_t *data; } TexturePages;
typedef struct { uint8_t bytes[128]; } FaceRecord;
typedef struct { unsigned count; FaceRecord entries[]; } FaceList;
void render_mode(RenderBuffer *,unsigned);
void render_attach(RenderBuffer *,uint8_t *,int,int);
void render_allocate(RenderBuffer *,int,int);
void render_release(RenderBuffer *);
void texture_back(TexturePages *);
void texture_reset(TexturePages *);
void texture_allocate(TexturePages *,unsigned);
void append_face(FaceList *,const FaceRecord *);
int color_group(unsigned,unsigned,unsigned,unsigned);
unsigned color_nearest(unsigned,unsigned,unsigned,const uint8_t *);
unsigned shade_nearest(int,int,int,const uint8_t *,int);
void brighten(uint32_t *,unsigned);
void remap_texture(uint8_t *,int,const uint8_t *,const uint8_t *);
void remap_texture_fast(uint8_t *,int,const uint8_t *,const uint8_t *);
#endif
