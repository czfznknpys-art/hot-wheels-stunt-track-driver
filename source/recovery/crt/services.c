#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "streams.h"

int crt_save_page(const char *path,const void *page)
{
    FILE *fp = fopen(path,"wb");
    if (!fp) return 0;
    int written = (int)fwrite(page,4096,1,fp);
    fclose(fp);
    return written;
}

/* The original checks length first, then ignores the read result. A capacity
   guard protects smaller caller buffers in the portable version. */
int crt_load_page(const char *path,void *page,size_t capacity)
{
    FILE *fp = fopen(path,"rb");
    if (!fp) return 0;
    long length = fseek(fp,0,SEEK_END) ? -1 : ftell(fp);
    fclose(fp);
    if (length <= 0 || (size_t)length > capacity) return 0;
    fp = fopen(path,"rb");
    if (fp) {
        size_t read_items = fread(page,(size_t)length,1,fp);
        (void)read_items;
        fclose(fp);
    }
    return 1;
}

int crt_change_dir(const char *path,int (*set_directory)(const char *),int (*last_error)(void))
{
    if (set_directory(path)) return 0;
    return last_error();
}

uint32_t crt_process_id(void)
{
    return (uint32_t)getpid();
}

void crt_setbuf(CrtStreams *s,CrtFile *file,uint8_t *buffer)
{
    crt_terminal(s,file);
    file->size = 4096;
    file->cursor = file->buffer = buffer;
    file->flags = (file->flags & ~0x700u) | (buffer ? 0x100 : CRT_UNBUF);
    if (!buffer) crt_buffer(s,file);
}

int crt_open_default(const char *path,unsigned flags,unsigned permission,
                     int (*open_shared)(const char *,unsigned,unsigned,unsigned))
{
    return open_shared(path,flags,0,permission);
}

/* This executable's heap failure handler declines to retry. */
int crt_retry_allocation(void)
{
    return 0;
}

int crt_get_echo(int pending,int (*read_key)(void),void (*echo)(int))
{
    int ch = read_key();
    if (!pending && ch != -1) echo(ch);
    return ch;
}

void crt_report(const char *message,int status,int (*handled)(const char *),
                void (*fatal)(const char *,int))
{
    if (!handled(message)) fatal(message,status);
}

typedef struct {
    void (*startup_callback)(void);
    uint8_t *thread;
} CrtProcess;

void crt_entry(CrtProcess *process,void (*game_startup)(void),void (*start)(CrtProcess *))
{
    process->startup_callback = game_startup;
    start(process);
}

uint8_t *crt_thread(CrtProcess *process)
{
    return process->thread;
}

uint8_t *crt_thread_field(CrtProcess *process)
{
    return crt_thread(process) + 0xda;
}

typedef struct {
    uint32_t (*module)(void);
    void (*setup)(int,uint32_t,uint32_t);
    void (*install)(uint32_t);
    void (*init)(void);
    void (*construct)(unsigned);
} CrtHooks;

void crt_init_process(CrtProcess *process,CrtHooks *hooks,uint32_t handler,
                      uint32_t environment,uint32_t stack_limit)
{
    hooks->setup(0,environment,hooks->module());
    hooks->install(handler);
    hooks->init();
    memcpy(crt_thread(process),&stack_limit,4);
    hooks->construct(255);
}

/* FINIT resets status, stack tags and precision. The historical FENI is
   inert on the target. FSTCW overwrites only the low word of the slot. */
typedef struct {
    uint16_t control, status, tags;
} CrtFpu;

uint32_t crt_single_precision(CrtFpu *fpu, uint32_t *slot)
{
    fpu->status = 0;
    fpu->tags = 0xffff;
    fpu->control = 0x037f;
    *slot = (*slot & 0xffff0000u) | fpu->control;
    *slot &= ~0x0300u;
    fpu->control = (uint16_t)*slot;
    return *slot;
}
