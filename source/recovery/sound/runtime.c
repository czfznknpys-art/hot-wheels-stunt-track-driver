#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

_Static_assert(sizeof(Geometry)==128,"face record size");

void make_face(Geometry *face,const float *points,int count)
{
    face->count = count;
    face->kind = 1;
    for (int i=0; i<count; ++i) {
        for (int axis=0; axis<3; ++axis) {
            float value = points[i*3+axis];
            face->coordinate[axis][i] = value;
            face->original[axis][i] = (int16_t)value;
        }
    }
    memset(face->offset,0,sizeof face->offset);
}

void marker_triangle(Geometry *face,int x,int y,int z)
{
    face->count = 3;
    face->kind = 2;
    face->projected[0][0] = x;
    face->projected[0][1] = x-10;
    face->projected[0][2] = x+10;
    face->projected[1][0] = y-10;
    face->projected[1][1] = y+10;
    face->projected[1][2] = y+10;
    for (int i=0; i<3; ++i) face->projected[2][i] = z;
}

static void shades(uint8_t *out,const uint8_t *palette,int percent,int maximum,int first,int count)
{
    memset(out,0,4096);
    uint8_t black = shade_nearest(0,0,0,palette,0);
    for (int level=0; level<16; ++level) {
        int scale = 32-(8-level)*percent/100;
        for (int i=first; i<first+count; ++i) {
            int rgb[3] = {palette[3*i],palette[3*i+1],palette[3*i+2]};
            if (abs(rgb[0]-rgb[2])<=8 && abs(rgb[0]-rgb[1])<=8)
                rgb[0] = rgb[1] = rgb[2] = (rgb[0]+rgb[1]+rgb[2])/3;
            for (int k=0; k<3; ++k) {
                int c = rgb[k];
                if (level>8) c = (c+level)*percent/100;
                else if (!level) c = k==2 ? (c+4)*percent/100 : c/2;
                else c = c*scale/32;
                rgb[k] = c<0 ? 0 : c>maximum ? maximum : c;
            }
            int best = shade_nearest(rgb[0],rgb[1],rgb[2],palette,level>8);
            out[level*256+i] = best<256 ? best : level<8 ? black : i;
        }
    }
}

void shade_table(uint8_t *out,const uint8_t *palette,int percent,int maximum)
{
    shades(out,palette,percent,maximum,0,256);
}

uint8_t *shade_range(uint8_t *out,const uint8_t *palette,int percent,int maximum,
                 int count,int first,int byte_offset,int colors)
{
    /* Global 00487f04 becomes a caller-owned pointer, reusable across builds.
       The input window starts at a byte offset. The output uses color indices. */
    if (!out) out = malloc(4096);
    if (!out) return NULL;
    uint8_t mask[768];
    for (int i=0; i<768; ++i) mask[i] = i%3==1 ? 0 : 255;
    memcpy(mask+byte_offset,palette+byte_offset,colors*3);
    shades(out,mask,percent,maximum,first,count);
    return out;
}

void contrast_rgb(int *rgb,int amount)
{
    float factor = abs(amount)*0.01;
    double scale = amount<0 ? 1.0+factor : 1/(1.0+factor);
    for (int i=0; i<3; ++i) rgb[i] = (float)((rgb[i]-128)*scale+128);
}

int format_string(char *out,const char *format,...)
{
    va_list args;
    va_start(args,format);
    int length = vsprintf(out,format,args);
    va_end(args);
    return length;
}

void pure_virtual(int *reported,void (*error)(const char *,int))
{
    if (*reported) return;
    *reported = 1;
    error("pure virtual function called!",1);
}

enum { APPEND_MODE=128, TEMPORARY=2048, STATIC_FILE=16384 };
enum { OPEN_RDWR=2, OPEN_WRITE=1, OPEN_CREATE=32, OPEN_APPEND=16,
       OPEN_TRUNCATE=64, OPEN_BINARY=512, OPEN_TEXT=256 };

BufferedFile *open_descriptor(FileSystem *fs,BufferedFile *file,const char *path,
                              int mode,unsigned flags,int sharing)
{
    file->flags = (file->flags & ~(READABLE|WRITABLE)) | flags;
    unsigned access = flags & BINARY ? OPEN_BINARY : OPEN_TEXT;
    int permissions = 0;
    if (mode=='r' || mode=='R') {
        if (flags & WRITABLE) access |= OPEN_RDWR;
    } else {
        access |= OPEN_CREATE | (flags & READABLE ? OPEN_RDWR : OPEN_WRITE);
        access |= flags & APPEND_MODE ? OPEN_APPEND : OPEN_TRUNCATE;
        permissions = 0600;
    }
    file->handle = fs->open(path,access,sharing,permissions);
    if (file->handle==-1) {
        fs->release(file);
        return NULL;
    }
    file->count = file->capacity = 0;
    file->base = NULL;
    if (flags & APPEND_MODE) fs->seek(file->handle,0,SEEK_END);
    fs->prepare(file);
    return file;
}

BufferedFile *open_shared(FileSystem *fs,const char *path,const char *mode,int sharing)
{
    unsigned flags = fs->mode(mode);
    if (!flags) return NULL;
    BufferedFile *file = fs->allocate();
    if (!file) return NULL;
    return open_descriptor(fs,file,path,*mode,flags,sharing);
}

BufferedFile *open_binary_file(FileSystem *fs,const char *path,const char *mode)
{
    return open_shared(fs,path,mode,0);
}

int finish_stream(FileSystem *fs,BufferedFile *file,int close_handle)
{
    if (!file->flags) return -1;
    int status = 0;
    if (file->flags & DIRTY) {
        if (file->write(file->handle,file->base,file->count)!=file->count) status = -1;
        else file->count = 0;
    }
    int position = buffered_position(file,fs->tell(file->handle));
    if (position!=-1) fs->seek(file->handle,position,SEEK_SET);
    if (close_handle) status |= fs->close(file->handle);
    if (file->flags & OWN_BUFFER) {
        free(file->base);
        file->base = NULL;
    }
    if (file->flags & TEMPORARY) fs->remove_temp(file);
    return status;
}

int discard_stream(FileSystem *fs,BufferedFile *file,int close_handle)
{
    int status = finish_stream(fs,file,close_handle);
    fs->release(file);
    return status;
}

int close_registered(FileSystem *fs,BufferedFile *file)
{
    for (FileNode *node=fs->active; node; node=node->next)
        if (node->file==file) return discard_stream(fs,file,1);
    return -1;
}

BufferedFile *reuse_stream(FileSystem *fs,BufferedFile *file)
{
    for (FileNode *node=fs->active; node; node=node->next) {
        if (node->file!=file) continue;
        if (file->flags & (READABLE|WRITABLE)) finish_stream(fs,file,1);
        return file;
    }
    for (FileNode **link=&fs->available; *link; link=&(*link)->next) {
        FileNode *node = *link;
        if (node->file!=file) continue;
        *link = node->next;
        node->next = fs->active;
        fs->active = node;
        return file;
    }
    return NULL;
}

BufferedFile *reopen_file(FileSystem *fs,BufferedFile *file,const char *path,const char *mode)
{
    unsigned flags = fs->mode(mode);
    if (!flags || !reuse_stream(fs,file)) return NULL;
    file->flags &= STATIC_FILE;
    return open_descriptor(fs,file,path,*mode,flags,0);
}

void *heap_take(Heap *heap,unsigned size)
{
    if (!size || size>0xffffffd4u) return NULL;
    size = (size+3)&~3u;
    if (size<12) size = 12;
    int expanded = 0;
    for (;;) {
        if (size<=heap->max_skipped || !heap->current) {
            heap->max_skipped = 0;
            heap->current = heap->first;
        }
        for (Arena *a=heap->current; a; a=a->next) {
            heap->current = a;
            void *p = heap->take(a,size);
            if (p) {
                heap->busy = 0;
                return p;
            }
            if (heap->max_skipped<a->largest) heap->max_skipped = a->largest;
        }
        if (!expanded && heap->grow(size)) expanded = 1;
        else if (heap->retry(size)) expanded = 0;
        else {
            heap->busy = 0;
            return NULL;
        }
    }
}

static int contains(const Arena *a,uintptr_t address)
{
    return a && a->start<=address && (!a->next || address<a->next->start);
}

void heap_return(Heap *heap,void *p)
{
    if (!p) return;
    Arena *a = heap->last_free;
    if (!contains(a,(uintptr_t)p)) {
        a = heap->first;
        while (a->next && !contains(a,(uintptr_t)p)) a = a->next;
    }
    heap->put(a,p);
    heap->last_free = a;
    if (heap->current && a->start<heap->current->start && heap->max_skipped<a->largest)
        heap->max_skipped = a->largest;
    heap->busy = 0;
}

char *copy_text(char *dest,const char *src)
{
    char *start = dest;
    while ((*dest++ = *src++) != 0) {}
    return start;
}

size_t text_length(const char *text)
{
    const char *end = text;
    while (*end) ++end;
    return end-text;
}

void *fill_bytes(void *dest,int value,size_t count)
{
    uint8_t *p = dest;
    while (count--) *p++ = value;
    return dest;
}
