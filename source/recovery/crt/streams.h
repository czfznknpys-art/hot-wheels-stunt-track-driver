#ifndef STUNT_CRT_STREAMS_H
#define STUNT_CRT_STREAMS_H
#include <stdint.h>

enum {
    CRT_READ = 1, CRT_WRITE = 2, CRT_PUSHED = 4, CRT_OWNED = 8,
    CRT_EOF = 16, CRT_ERR = 32, CRT_LINE = 512, CRT_UNBUF = 1024,
    CRT_DIRTY = 4096, CRT_TERM = 8192, CRT_DYNAMIC = 16384
};

typedef struct CrtFile {
    uint8_t *cursor;
    uint32_t count;
    uint8_t *buffer;
    uint32_t flags;
    int fd;
    uint32_t size;
    uint8_t fallback[2];
} CrtFile;

typedef struct CrtNode {
    struct CrtNode *next;
    CrtFile *file;
} CrtNode;

typedef struct {
    CrtNode *active, *idle;
    CrtFile fixed[20];
    int error;
    int (*terminal)(int);
    int (*get)(CrtFile *);
    int (*write)(int, const void *, uint32_t);
    int (*seek)(int, int32_t, int);
} CrtStreams;

typedef struct CrtScan {
    int (*get)(struct CrtScan *);
    int (*putback)(int, struct CrtScan *);
    CrtFile *file;
    int32_t width;
    uint32_t mode;
    CrtStreams *streams;
} CrtScan;

CrtFile *crt_acquire(CrtStreams *);
void crt_recycle(CrtStreams *, CrtFile *);
void crt_dispose(CrtStreams *);
void crt_terminal(CrtStreams *, CrtFile *);
void crt_buffer(CrtStreams *, CrtFile *);
int crt_pushback(CrtStreams *, CrtFile *, int);
int crt_flush(CrtStreams *, CrtFile *);
int crt_flush_mask(CrtStreams *, uint32_t);
int crt_flush_all(CrtStreams *);
int crt_fflush(CrtStreams *, CrtFile *);
char *crt_read_line(CrtStreams *, CrtFile *, char *, int);
int crt_buffered_get(CrtFile *);
int crt_file_get(CrtScan *);
int crt_file_unget(int, CrtScan *);
int crt_next(CrtScan *);
int crt_return(int, CrtScan *);
int crt_spaces(CrtScan *);
int crt_chars(CrtScan *, void *);
int crt_token(CrtScan *, void *);
#endif
