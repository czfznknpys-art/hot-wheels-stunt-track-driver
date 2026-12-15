#include "startup.h"
#include <stdlib.h>
#include <string.h>

/* Caller serializes descriptor access. Services return -1 for OS failures.
   Window console callbacks take an opaque window instead of the descriptor. */
typedef struct {
    int error;
    int (*read)(int,void *,uint32_t);
    int (*write)(int,const void *,uint32_t);
    int (*seek)(int,int32_t,int);
    int (*close)(int);
    int (*append)(int);
    void (*clear)(int);
    void *(*window)(int);
    int (*window_read)(void *,void *,uint32_t);
    int (*window_write)(void *,const void *,uint32_t);
    void (*detach)(int);
    void (*window_close)(void *);
    int (*last_error)(void);
} CrtIO;

int crt_fd_read(CrtIO *io, int fd, void *dst, uint32_t length)
{
    void *window = io->window_read ? io->window(fd) : NULL;
    if (window) return io->window_read(window,dst,length);
    int n = io->read(fd,dst,length);
    return n == -1 ? io->last_error() : n;
}

int crt_fd_seek(CrtIO *io, int fd, int32_t offset, int origin)
{
    int pos = io->seek(fd,offset,origin);
    if (pos == -1) io->last_error();
    return pos;
}

int crt_fd_tell(CrtIO *io, int fd)
{
    return crt_fd_seek(io,fd,0,1);
}

int crt_fd_write(CrtIO *io, int fd, const void *src, uint32_t length)
{
    if (io->append(fd) && io->seek(fd,0,2) == -1) return io->last_error();
    void *window = io->window_write ? io->window(fd) : NULL;
    if (window) return io->window_write(window,src,length);
    int n = io->write(fd,src,length);
    if (n == -1) return io->last_error();
    if ((uint32_t)n != length) io->error = 12;
    return n;
}

int crt_fd_close(CrtIO *io, int fd)
{
    void *window = io->window_close ? io->window(fd) : NULL;
    if (window) {
        io->detach(fd);
        io->window_close(window);
    } else if (!io->close(fd)) {
        io->error = 4;
        return -1;
    }
    io->clear(fd);
    return 0;
}

/* The Win32 path after access and share translation. Try an existing
   file first, then retry with the creation disposition when requested. */
int crt_create(CrtOpen *api, const char *path, unsigned flags, unsigned permissions,
               unsigned access, unsigned share)
{
    unsigned attr = 128;
    unsigned first = (flags & 64) ? 5 : 3;
    unsigned retry = (flags & 64) ? 2 : 4;
    if (flags & 32) {
        if ((permissions & ~api->mask & 384) == 256) attr = 1;
        if (flags & 1024) first = retry = 1;
    }
    int handle = api->open_file(path,access,share,first,attr);
    if (handle == -1 && (flags & 32)) handle = api->open_file(path,access,share,retry,attr);
    return handle == -1 ? api->last_error() : handle;
}

typedef struct {
    void *(*alloc)(uint32_t);
    void (*release)(void *);
    uint32_t (*available)(void *);
    void *(*expand)(void *,uint32_t);
} CrtHeap;

void *crt_resize(CrtHeap *heap, void *ptr, uint32_t size)
{
    if (!ptr) return heap->alloc(size);
    if (!size) {
        heap->release(ptr);
        return NULL;
    }
    uint32_t old = heap->available(ptr);
    void *result = heap->expand(ptr,size);
    if (result) return result;
    result = heap->alloc(size);
    if (!result) {
        heap->expand(ptr,old);
        return NULL;
    }
    memcpy(result,ptr,old);
    heap->release(ptr);
    return result;
}

const char *crt_arguments(const char *command)
{
    if (*command == '"') {
        ++command;
        while (*command && *command != '"') ++command;
        if (*command) ++command;
    } else {
        while (*command && *command != ' ' && (*command < 9 || *command > 13)) ++command;
    }
    while (*command == ' ' || (*command >= 9 && *command <= 13)) ++command;
    return command;
}

void crt_store_char(char **cursor, uint32_t *count, int ch)
{
    *(*cursor)++ = (char)ch;
    ++*count;
}

typedef struct {
    void (*before)(void);
    void (*close)(void);
    void (*after)(void);
    void (*optional)(void);
    void (*cleanup)(void);
    void (*finalize)(int,int);
    void (*finish)(void);
    void (*exit_process)(int);
} CrtShutdown;

void crt_exit_process(CrtShutdown *hooks, int status)
{
    hooks->cleanup();
    hooks->finalize(0,255);
    hooks->finish();
    hooks->exit_process(status);
}

void crt_quick_exit(CrtShutdown *hooks, int status)
{
    hooks->close();
    hooks->after();
    if (hooks->optional) hooks->optional();
    crt_exit_process(hooks,status);
}

void crt_normal_exit(CrtShutdown *hooks, int status)
{
    hooks->before();
    hooks->close();
    crt_quick_exit(hooks,status);
}

static int console_name(const char *path)
{
    const char *name = "con";
    while (*name) {
        unsigned char ch = (unsigned char)*path++;
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        if (ch != *name++) return 0;
    }
    return !*path;
}

/* 00433d21. Flags 0x100/0x200 choose text/binary, independent of the
   read/write bits. In the retail table bit 14 marks an initialized entry. */
int crt_open_shared(CrtFiles *files,const char *path,unsigned flags,
                    unsigned sharing,unsigned permissions)
{
    if (files->count >= files->limit) {
        uint32_t i = 0;
        while (i < files->count && files->handles[i]) ++i;
        if (i == files->count) {
            files->error = 11;
            return -1;
        }
    }
    unsigned access = flags & 7;
    unsigned mode = 0;
    int fd;
    if (files->console && console_name(path)) {
        fd = files->publish(++files->serial);
        if (fd < 0) return fd;
        files->console(0,fd,-1);
        mode = 0x2000;
    } else {
        unsigned desired = access == 2 ? 0xc0000000u : access == 1 ? 0x40000000u : 0x80000000u;
        unsigned share = !sharing || sharing == 64 ? 3 : sharing == 32 ? 1 : sharing == 48 ? 2 : 0;
        int handle = crt_create(&files->api,path,flags,permissions,desired,share);
        if (handle == -1) return -1;
        fd = files->publish((uint32_t)handle);
        if (fd < 0) return fd;
        if (files->terminal(fd)) mode = 0x2000;
    }
    if (access <= 2) mode |= access + 1;
    if (flags & 0x10) mode |= 0x80;
    if ((flags & 0x200) || (!(flags & 0x300) && files->default_mode == 0x200))
        mode |= 0x40;
    files->modes[fd] = mode | 0x4000;
    return fd;
}

static char *copy_text(const char *text)
{
    size_t len = strlen(text) + 1;
    char *copy = malloc(len);
    if (copy) memcpy(copy,text,len);
    return copy;
}

/* Three strings are owned by the CRT. Arguments points inside command.
   The environment block and thread allocation belong to platform services. */
void crt_startup_release(CrtStartup *state)
{
    free(state->program);
    free(state->command);
    free(state->module);
    state->program = state->command = state->module = NULL;
    state->arguments = NULL;
}

/* 00434034. EXE initialization exits on a missing initial thread. A DLL
   instead returns failure and lets its loader decide what to do. */
int crt_startup(CrtStartup *state,const CrtStartupServices *os,int library,
                uint8_t *thread,uint32_t module)
{
    *state = (CrtStartup){.library=library};
    state->thread = os->init_thread(thread);
    if (!state->thread) {
        if (!library) os->exit_process(1);
        return 0;
    }
    os->standard_handles();
    state->environment = os->environment();
    char path[260];
    os->module_name(0,path,sizeof(path));
    path[sizeof(path)-1] = 0;
    state->program = copy_text(path);
    state->command = copy_text(os->command_line());
    if (!state->command) {
        crt_startup_release(state);
        return 0;
    }
    state->arguments = crt_arguments(state->command);
    if (library) {
        os->module_name(module,path,sizeof(path));
        path[sizeof(path)-1] = 0;
        state->module = copy_text(path);
    }
    uint32_t version = os->version();
    state->version_high = (uint8_t)(version >> 24);
    state->version_build = (version >> 16) & 15;
    state->version_low = (uint16_t)version;
    return 1;
}
