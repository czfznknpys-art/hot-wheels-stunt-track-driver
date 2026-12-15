#include "winmedia.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

enum { PCX_RLE=0xc0, PCX_MAX_RUN=63, PCX_HEADER=128, PCX_PALETTE=768 };

static void put_word(uint8_t *out, unsigned value)
{
    out[0] = value;
    out[1] = value >> 8;
}

int save_pcx(const uint8_t *pixels, const uint8_t *palette, const char *path,
             int width, int height)
{
    if (!pixels || !palette || !path || width<1 || width>UINT16_MAX ||
        height<1 || height>UINT16_MAX) return 0;
    uint8_t header[PCX_HEADER] = {10,5,1,8};
    put_word(header+8,width-1);
    put_word(header+10,height-1);
    put_word(header+12,width);
    put_word(header+14,height);
    header[65] = 1;
    put_word(header+66,width);
    FILE *file = fopen(path,"wb");
    if (!file) return 0;
    int ok = 0;
    if (fwrite(header,1,sizeof header,file) != sizeof header) goto done;
    for (int y=0; y<height; ++y) {
        for (int left=width; left>0;) {
            int count = 1;
            while (count<left && count<PCX_MAX_RUN && pixels[count]==pixels[0]) ++count;
            if ((count>1 || pixels[0]>=PCX_RLE) && putc(PCX_RLE|count,file)==EOF)
                goto done;
            if (putc(*pixels,file)==EOF) goto done;
            pixels += count;
            left -= count;
        }
    }
    if (putc(12,file)==EOF) goto done;
    ok = fwrite(palette,1,PCX_PALETTE,file)==PCX_PALETTE;
done:
    return fclose(file)==0 && ok;
}

static void setting(ReadMachineString read, const char *name, char *out)
{
    const char *key = "SOFTWARE\\MATTEL\\STUNT TRACK DRIVER\\1.0";
    if (!read(key,name,out,SETTING_SIZE)) out[0] = 0;
}

void read_registry_setting(ReadMachineString read, char *out)
{
    setting(read,"InstallPath",out);
}

void read_cd_directory(ReadMachineString read, char *out)
{
    setting(read,"CDDATADIR",out);
}

void media_message(void (*show)(const char *,const char *), const char *title,
                   const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args,format);
    vsnprintf(text,sizeof text,format,args);
    va_end(args);
    show(title,text);
}

void media_close(MusicReader *reader)
{
    if (reader->file) {
        fclose(reader->file);
        reader->file = NULL;
    }
}

void media_shutdown(Media *media)
{
    MusicReader *reader = &media->reader;
    if (reader->active) {
        media->host->stop(media->slot);
        reader->active = 0;
        media_close(reader);
    }
    // The original also stops unconditionally before releasing the buffer.
    media->host->stop(media->slot);
    media->host->release(media->slot);
    media->allocated[media->slot] = 0;
    free(media->packed);
    media->packed = NULL;
    free(media->cache);
    media->cache = NULL;
}

void init_dsound(Media *media)
{
    enum { EXCLUSIVE=3 };
    if (media->enabled || media->host->create() || media->host->cooperate(EXCLUSIVE)) return;
    media->reader = (MusicReader){0};
    memset(media->allocated,0,sizeof media->allocated);
    media->enabled = 1;
}

uint32_t media_word(FILE *file)
{
    uint8_t b[4];
    if (fread(b,4,1,file)!=1) return UINT32_MAX;
    return b[0] | b[1]<<8 | b[2]<<16 | (uint32_t)b[3]<<24;
}

size_t media_read(FILE *file, void *out, size_t size)
{
    return fread(out,size,1,file)*size;
}

static void read_format(Media *media, FILE *file)
{
    enum { SLAG=0x47414c53, WAVE=0x45564157, FMT=0x20746d66, DATA=0x61746164 };
    if (media_word(file)!=SLAG || media_word(file)==UINT32_MAX ||
        media_word(file)!=WAVE || media_word(file)!=FMT) return;
    uint32_t length = media_word(file);
    if (length>sizeof media->format || media_read(file,media->format,length)!=length) return;
    if (media_word(file)==DATA) media_word(file);
}

static void prepare_buffer(Media *media, const char *path)
{
    enum { CONTROL_FREQUENCY=32, CONTROL_PAN=64, CONTROL_VOLUME=128 };
    const MediaHost *host = media->host;
    media->reader = (MusicReader){0};
    media->slot = MUSIC_SLOT;
    if (media->allocated[MUSIC_SLOT]) {
        if (!host->status(MUSIC_SLOT)) {
            host->stop(MUSIC_SLOT);
            host->release(MUSIC_SLOT);
        }
        media->allocated[MUSIC_SLOT] = 0;
    }
    // Mono 16-bit PCM at 22050 Hz.
    uint8_t fallback[18] = {1,0,1};
    put_word(fallback+4,22050);
    put_word(fallback+8,44100);
    put_word(fallback+12,2);
    put_word(fallback+14,16);
    FILE *file = path ? fopen(path,"rb") : NULL;
    const uint8_t *format = fallback;
    if (file) {
        read_format(media,file);
        fclose(file);
        format = media->format;
    }
    unsigned flags = CONTROL_FREQUENCY | CONTROL_PAN | CONTROL_VOLUME;
    if (!host->create_buffer(MUSIC_SLOT,flags,MUSIC_BYTES,format))
        media->allocated[MUSIC_SLOT] = 1;
}

void media_file_buffer(Media *media, const char *path)
{
    prepare_buffer(media,path);
}

void media_default_buffer(Media *media)
{
    prepare_buffer(media,NULL);
}

void media_prepare(Media *media, const char *path)
{
    if (media->enabled) prepare_buffer(media,path);
}

void lock_unlock_audio_buffer(const MediaHost *host, const void *data, unsigned size)
{
    void *first = NULL, *second = NULL;
    unsigned a = 0, b = 0;
    if (host->lock(size,&first,&a,&second,&b)) return;
    if (data && a<=size && b<=size-a && (!a || first) && (!b || second)) {
        if (a) memcpy(first,data,a);
        if (b) memcpy(second,(const uint8_t *)data+a,b);
    }
    host->unlock(first,a,second,b);
}

long media_size(const char *path)
{
    FILE *file = fopen(path,"rb");
    if (!file) return 0;
    long size = fseek(file,0,SEEK_END)==0 ? ftell(file) : -1;
    fclose(file);
    return size < 0 ? 0 : size;
}
