#include "runtime.h"
#include "../../assets/assets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* The caller supplies descriptor I/O and may provide a buffer.
   The native runtime owned the allocation, locking and errno translation. */
int stream_refill(BufferedFile *file)
{
    file->cursor = file->base;
    file->flags &= ~PUSHED;
    unsigned n = file->flags & UNBUFFERED ? 1 : file->capacity;
    int got = file->read(file->handle,file->base,n);
    if (got <= 0) file->flags |= got ? IO_ERROR : AT_END;
    file->count = got > 0 ? got : 0;
    return file->count;
}

int stream_fetch(BufferedFile *file)
{
    if (!stream_refill(file)) return EOF;
    --file->count;
    return *file->cursor++;
}

static int next_char(BufferedFile *file)
{
    if (!file->count) return stream_fetch(file);
    --file->count;
    return *file->cursor++;
}

int stream_get_char(BufferedFile *file)
{
    if (!(file->flags & READABLE)) {
        file->flags |= IO_ERROR;
        return EOF;
    }
    int c = next_char(file);
    if (!(file->flags & BINARY)) {
        if (c=='\r') c = next_char(file);
        if (c==26) {
            file->flags |= AT_END;
            return EOF;
        }
    }
    return c;
}

unsigned stream_read_items(void *dest,unsigned width,unsigned count,BufferedFile *file)
{
    if (!(file->flags & READABLE)) {
        file->flags |= IO_ERROR;
        return 0;
    }
    unsigned bytes = width*count;
    if (!bytes) return 0;
    uint8_t *out = dest;
    unsigned done = 0;
    while (done<bytes) {
        if (!(file->flags & BINARY)) {
            int c = stream_get_char(file);
            if (c==EOF) break;
            out[done++] = c;
        } else if (file->count) {
            unsigned n = file->count;
            if (n>bytes-done) n = bytes-done;
            memcpy(out+done,file->cursor,n);
            file->count -= n;
            file->cursor += n;
            done += n;
        } else if (bytes-done >= (unsigned)file->capacity || file->flags & UNBUFFERED) {
            file->cursor = file->base;
            int got = file->read(file->handle,out+done,bytes-done);
            if (got<=0) {
                file->flags |= got ? IO_ERROR : AT_END;
                break;
            }
            done += got;
        } else if (!stream_refill(file)) break;
    }
    return done/width;
}

int digit_hex(int n)
{
    return n<10 ? '0'+n : 'a'+n-10;
}

void temp_name(char *out,unsigned process,unsigned sequence)
{
    out[0] = 't';
    for (int i=4; i>=1; --i) {
        out[i] = digit_hex(process&15);
        process >>= 4;
    }
    out[5] = '_';
    out[6] = digit_hex((sequence>>4)&15);
    out[7] = digit_hex(sequence&15);
    strcpy(out+8,".tmp");
}

int seek_buffer(BufferedFile *file,int delta)
{
    file->flags &= ~AT_END;
    if (delta>file->count || delta<file->base-file->cursor) {
        file->count = 0;
        file->cursor = file->base;
        return 1;
    }
    file->cursor += delta;
    file->count -= delta;
    return 0;
}

static void prepare_output(BufferedFile *file)
{
    if (file->base) return;
    if (!file->capacity)
        file->capacity = file->flags & BY_LINE ? 134 : file->flags & UNBUFFERED ? 1 : 4096;
    file->base = malloc(file->capacity);
    if (file->base) {
        file->flags |= OWN_BUFFER;
    } else {
        file->flags &= ~(FULL_BUFFER|BY_LINE|OWN_BUFFER);
        file->flags |= UNBUFFERED;
        file->capacity = 1;
        file->base = &file->fallback;
    }
    file->cursor = file->base;
    file->count = 0;
}

static int flush_output(BufferedFile *file)
{
    int remaining = file->count;
    const uint8_t *p = file->base;
    file->flags &= ~DIRTY;
    file->cursor = file->base;
    file->count = 0;
    while (remaining>0) {
        int n = file->write(file->handle,p,remaining);
        if (n<=0) {
            file->flags |= IO_ERROR;
            return EOF;
        }
        p += n;
        remaining -= n;
    }
    return 0;
}

static int output_byte(BufferedFile *file,int c,unsigned flush_flags)
{
    file->flags |= DIRTY;
    *file->cursor++ = c;
    if (++file->count==file->capacity || (file->flags & flush_flags))
        return flush_output(file);
    return 0;
}

int stream_put_char(int c,BufferedFile *file)
{
    if (!(file->flags & WRITABLE)) {
        file->flags |= IO_ERROR;
        return EOF;
    }
    prepare_output(file);
    unsigned flush_flags = UNBUFFERED;
    if (c=='\n') {
        flush_flags |= BY_LINE;
        if (!(file->flags & BINARY) && output_byte(file,'\r',0)) return EOF;
    }
    return output_byte(file,c,flush_flags) ? EOF : c;
}

unsigned stream_write_items(const void *data,unsigned width,unsigned count,BufferedFile *file)
{
    if (!(file->flags & WRITABLE)) {
        file->flags |= IO_ERROR;
        return 0;
    }
    const uint8_t *p = data;
    unsigned bytes = width*count;
    if (!bytes) return 0;
    prepare_output(file);
    unsigned saved = file->flags & (AT_END|IO_ERROR);
    file->flags &= ~(AT_END|IO_ERROR);
    unsigned done = 0;
    if (file->flags & BINARY) {
        while (done<bytes) {
            unsigned left = bytes-done;
            if (!file->count && left>=(unsigned)file->capacity) {
                /* Bypass the buffer on whole sectors, or the entire short
                   request when the configured buffer is smaller than one. */
                unsigned sectors = left & ~511u;
                int n = file->write(file->handle,p+done,sectors ? sectors : left);
                if (n<=0) {
                    file->flags |= IO_ERROR;
                    break;
                }
                done += n;
            } else {
                unsigned n = file->capacity-file->count;
                if (n>left) n = left;
                memcpy(file->cursor,p+done,n);
                file->flags |= DIRTY;
                file->cursor += n;
                file->count += n;
                done += n;
                if (file->count==file->capacity || file->flags & UNBUFFERED)
                    if (flush_output(file)) break;
            }
        }
    } else {
        /* Temporarily buffer text output so CR/LF translation can batch
           its writes even when the stream normally flushes each byte. */
        unsigned batch = file->flags & UNBUFFERED;
        if (batch) file->flags = (file->flags & ~UNBUFFERED) | FULL_BUFFER;
        while (done<bytes) {
            stream_put_char(p[done],file);
            if (file->flags & (AT_END|IO_ERROR)) break;
            ++done;
        }
        if (batch) {
            file->flags = (file->flags & ~FULL_BUFFER) | UNBUFFERED;
            if (file->flags & DIRTY) flush_output(file);
            else file->flags &= ~AT_END;
        }
    }
    if (file->flags & IO_ERROR) done = 0;
    file->flags |= saved;
    return done/width;
}

void format_char(FormatOutput *out,char c)
{
    *out->cursor++ = c;
    ++out->count;
}

int buffered_position(BufferedFile *file,int position)
{
    if (position==-1) return -1;
    return position + (file->flags & DIRTY ? file->count : -file->count);
}

static long file_length(FILE *file)
{
    fseek(file,0,SEEK_END);
    long size = ftell(file);
    fseek(file,0,SEEK_SET);
    return size;
}

long binary_size(const char *path)
{
    FILE *file = fopen(path,"rb");
    if (!file) return 0;
    long n = file_length(file);
    fclose(file);
    return n;
}

/* The caller provides binary_size(path) bytes of storage. */
long binary_load(const char *path,void *dest)
{
    FILE *file = fopen(path,"rb");
    if (!file) return 0;
    long n = file_length(file);
    if (n>0 && fread(dest,n,1,file)!=1) n=0;
    fclose(file);
    return n;
}

int binary_save(const char *path,const void *data,size_t bytes)
{
    FILE *file = fopen(path,"wb");
    if (!file) return 0;
    int result = fwrite(data,bytes,1,file);
    fclose(file);
    return result;
}

void render_mode(RenderBuffer *view,unsigned mode)
{
    view->mode = mode;
}

void render_attach(RenderBuffer *view,uint8_t *pixels,int width,int height)
{
    view->base = pixels;
    view->width = width;
    view->height = height;
    if (pixels) view->end = pixels + width*height;
}

void render_release(RenderBuffer *view)
{
    if (view->base && view->owned) {
        free(view->base);
        view->base = NULL;
        view->owned = 0;
    }
}

void render_allocate(RenderBuffer *view,int width,int height)
{
    render_release(view);
    render_attach(view,malloc(width*height),width,height);
    view->owned = 1;
}

void texture_back(TexturePages *pages)
{
    if (pages->used) --pages->used;
}

void texture_reset(TexturePages *pages)
{
    pages->used = 0;
}

void texture_allocate(TexturePages *pages,unsigned count)
{
    free(pages->data);
    pages->bytes = ((count+1)/2)*32768;
    texture_reset(pages);
    pages->data = malloc(pages->bytes);
}

void append_face(FaceList *faces,const FaceRecord *face)
{
    faces->entries[faces->count++] = *face;
}

int color_group(unsigned r,unsigned g,unsigned b,unsigned fallback)
{
    static const int groups[] = {0,11,7,9,11,8,10,12,1,4,2,5,3,6};
    if (fallback) return groups[fallback];
    if (r==g && g==b) return 0;
    if (g==b) return r>g ? 7 : 8;
    if (r==b) return g>r ? 9 : 10;
    if (r==g) return b>r ? 11 : 12;
    if (r>g && r>b) return 1;
    return g>b ? 2 : 3;
}

static int transparent(const uint8_t *rgb)
{
    return rgb[0]==255 && !rgb[1] && rgb[2]==255;
}

unsigned color_nearest(unsigned r,unsigned g,unsigned b,const uint8_t *palette)
{
    int group = color_group(r,g,b,0);
    float red = r/255.0, green = g/255.0, blue = b/255.0;
    float best = 200;
    unsigned index = 256;
    for (int pass=0; pass<4; ++pass) {
        for (int i=pass ? 2 : 1; i<256; ++i) {
            const uint8_t *p = palette+3*i;
            if (transparent(p)) continue;
            if (group>=0 && color_group(p[0],p[1],p[2],0)!=group) continue;
            double dr = red-p[0]/255.0, dg = green-p[1]/255.0, db = blue-p[2]/255.0;
            double distance = sqrt(dr*dr+dg*dg+db*db);
            if (distance<best) {
                best = distance;
                index = i;
            }
        }
        if (index!=256) break;
        if (!pass) group = color_group(0,0,0,group+1);
        else group = pass==1 ? 0 : -1;
    }
    return index&255;
}

static int square(int n) { return n*n; }

unsigned shade_nearest(int r,int g,int b,const uint8_t *palette,int lighter)
{
    int group = color_group(r,g,b,0);
    int intensity = square(r)+square(g)+square(b);
    int limit = 0x3000;
    unsigned index = 256;
    for (int pass=0; pass<5 && index==256; ++pass) {
        if (pass==3) {
            group = 0;
            limit = 0xc00;
        } else if (pass) {
            limit += 0xc00;
            if (pass==4) group = -1;
        }
        for (int i=pass ? 2 : 1; i<=254; ++i) {
            const uint8_t *p = palette+3*i;
            if (transparent(p)) continue;
            if (group>=0 && color_group(p[0],p[1],p[2],0)!=group) continue;
            int value = square(p[0])+square(p[1])+square(p[2]);
            int distance = square(p[0]-r)+square(p[1]-g)+square(p[2]-b);
            if (distance<limit && (lighter ? value>=intensity : value<=intensity)) {
                limit = distance;
                index = i;
            }
        }
    }
    return index;
}

void brighten(uint32_t *rgb,unsigned step)
{
    for (int i=0; i<3; ++i) {
        unsigned value = rgb[i]+4*step;
        rgb[i] = value<255 ? value : 255;
    }
}

static unsigned map_color(const uint8_t *p,const uint8_t *palette)
{
    return color_nearest((uint8_t)(p[0]*4),(uint8_t)(p[1]*4),(uint8_t)(p[2]*4),palette);
}

void remap_texture(uint8_t *pixels,int count,const uint8_t *source,const uint8_t *palette)
{
    if (count>=256) {
        uint8_t map[256];
        for (int i=0; i<256; ++i) map[i] = map_color(source+3*i,palette);
        for (int i=0; i<count; ++i)
            if (pixels[i]) pixels[i] = map[pixels[i]];
    } else {
        for (int i=0; i<count; ++i)
            if (pixels[i]) pixels[i] = map_color(source+3*pixels[i],palette);
    }
}

void remap_texture_fast(uint8_t *pixels,int count,const uint8_t *source,const uint8_t *palette)
{
    for (int i=0; i<count; ++i) {
        const uint8_t *p = source+3*pixels[i];
        if (pixels[i]) pixels[i] = texture_nearest(4*p[0],4*p[1],4*p[2],palette);
    }
}

int stream_seek(BufferedFile *file,int offset,int origin,int (*tell)(int),int (*seek)(int,int,int))
{
    if (file->flags & (WRITABLE|PUSHED)) {
        if (file->flags & DIRTY) {
            if (flush_output(file)) return -1;
        } else {
            if (origin==SEEK_CUR) offset -= file->count;
            file->count = 0;
            file->cursor = file->base;
        }
        file->flags &= ~(AT_END|PUSHED);
    } else if (origin==SEEK_SET) {
        int delta = offset - (tell(file->handle)-file->count);
        if (!seek_buffer(file,delta)) return 0;
    } else if (origin==SEEK_CUR) {
        int unread = file->count;
        if (!seek_buffer(file,offset)) return 0;
        offset -= unread;
    } else if (origin==SEEK_END) {
        file->flags &= ~AT_END;
        file->cursor = file->base;
        file->count = 0;
    } else return -1;
    return seek(file->handle,offset,origin)==-1 ? -1 : 0;
}
