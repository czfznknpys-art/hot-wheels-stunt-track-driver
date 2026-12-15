#include "streams.h"
#include <stdlib.h>
#include <string.h>

CrtFile *crt_acquire(CrtStreams *s)
{
    CrtNode *node = s->idle;
    CrtFile *file = NULL;
    uint32_t flags = CRT_READ | CRT_WRITE;
    if (node) {
        s->idle = node->next;
        file = node->file;
        flags |= file->flags & CRT_DYNAMIC;
    } else {
        for (unsigned i = 0; i < 20; i++) {
            if (!(s->fixed[i].flags & (CRT_READ | CRT_WRITE))) {
                file = &s->fixed[i];
                break;
            }
        }
        node = malloc(sizeof(*node) + (file ? 0 : sizeof(*file)));
        if (!node) {
            s->error = 5;
            return NULL;
        }
        if (!file) {
            file = (CrtFile *)(node+1);
            flags |= CRT_DYNAMIC;
        }
    }
    *file = (CrtFile){.flags = flags};
    node->next = s->active;
    node->file = file;
    s->active = node;
    return file;
}

void crt_recycle(CrtStreams *s, CrtFile *file)
{
    for (CrtNode **p = &s->active; *p; p = &(*p)->next) {
        if ((*p)->file == file) {
            CrtNode *node = *p;
            file->flags |= CRT_READ | CRT_WRITE;
            *p = node->next;
            node->next = s->idle;
            s->idle = node;
            return;
        }
    }
}

void crt_dispose(CrtStreams *s)
{
    while (s->idle) {
        CrtNode *node = s->idle;
        s->idle = node->next;
        free(node);
    }
}

void crt_terminal(CrtStreams *s, CrtFile *file)
{
    if (!(file->flags & CRT_TERM) && s->terminal(file->fd)) {
        file->flags |= CRT_TERM;
        if (!(file->flags & 0x700)) file->flags |= CRT_LINE;
    }
}

void crt_buffer(CrtStreams *s, CrtFile *file)
{
    crt_terminal(s,file);
    if (!file->size)
        file->size = (file->flags & CRT_LINE) ? 134 : (file->flags & CRT_UNBUF) ? 1 : 4096;
    file->buffer = malloc(file->size);
    if (file->buffer) {
        file->flags |= CRT_OWNED;
    } else {
        file->size = 1;
        file->flags = (file->flags & ~0x700u) | CRT_UNBUF;
        file->buffer = file->fallback;
    }
    file->cursor = file->buffer;
    file->count = 0;
}

int crt_pushback(CrtStreams *s, CrtFile *file, int ch)
{
    if (ch == -1 || (file->flags & CRT_DIRTY) || !(file->flags & CRT_READ)) return -1;
    if (!file->buffer) crt_buffer(s,file);
    if (!file->count) {
        file->cursor = file->buffer + file->size - 1;
        file->flags |= CRT_PUSHED;
    } else {
        if (file->cursor == file->buffer) return -1;
        if (*--file->cursor != ch) file->flags |= CRT_PUSHED;
    }
    ++file->count;
    *file->cursor = (uint8_t)ch;
    file->flags &= ~CRT_EOF;
    return (uint8_t)ch;
}

int crt_flush(CrtStreams *s, CrtFile *file)
{
    int status = 0;
    if (file->flags & CRT_DIRTY) {
        file->flags &= ~CRT_DIRTY;
        if (file->buffer && (file->flags & CRT_WRITE)) {
            uint32_t left = file->count;
            uint8_t *p = file->buffer;
            while (left) {
                int n = s->write(file->fd,p,left);
                if (n <= 0) {
                    if (!n) s->error = 12;
                    status = -1;
                    break;
                }
                p += n;
                left -= n;
            }
        }
    } else if (file->buffer) {
        file->flags &= ~CRT_EOF;
        if (!(file->flags & CRT_TERM) && file->count &&
            s->seek(file->fd,(int32_t)(0u - file->count),1) == -1) status = -1;
    }
    if (status) file->flags |= CRT_ERR;
    file->cursor = file->buffer;
    file->count = 0;
    return status;
}

int crt_flush_mask(CrtStreams *s, uint32_t mask)
{
    int matched = 0;
    for (CrtNode *n = s->active; n; n = n->next) {
        if (n->file->flags & mask) {
            ++matched;
            if (n->file->flags & CRT_DIRTY) crt_flush(s,n->file);
        }
    }
    return matched;
}

int crt_flush_all(CrtStreams *s)
{
    return crt_flush_mask(s,UINT32_MAX);
}

int crt_fflush(CrtStreams *s, CrtFile *file)
{
    if (file) return crt_flush(s,file);
    crt_flush_all(s);
    return 0;
}

char *crt_read_line(CrtStreams *s, CrtFile *file, char *dst, int size)
{
    char *p = dst;
    unsigned saved = file->flags & (CRT_EOF | CRT_ERR);
    file->flags &= ~(CRT_EOF | CRT_ERR);
    int ch = 0;
    while (size > 1) {
        ch = s->get ? s->get(file) : crt_buffered_get(file);
        if (ch == -1) break;
        *p++ = (char)ch;
        if ((uint8_t)ch == '\n') break;
        --size;
    }
    if (ch == -1 && (p == dst || (file->flags & CRT_ERR))) dst = NULL;
    else *p = 0;
    file->flags |= saved;
    return dst;
}

int crt_file_get(CrtScan *scan)
{
    int ch = scan->streams->get ? scan->streams->get(scan->file) : crt_buffered_get(scan->file);
    if (ch == -1) scan->mode |= 2;
    return ch;
}

int crt_file_unget(int ch, CrtScan *scan)
{
    return crt_pushback(scan->streams,scan->file,ch);
}

int crt_next(CrtScan *scan)
{
    return scan->get(scan);
}

int crt_return(int ch, CrtScan *scan)
{
    return scan->putback(ch,scan);
}

static int white(int ch)
{
    return ch == ' ' || (ch >= 9 && ch <= 13);
}

int crt_spaces(CrtScan *scan)
{
    int n = 0, ch;
    while (white(ch = crt_next(scan))) ++n;
    if (!(scan->mode & 2)) crt_return(ch,scan);
    return n;
}

static void store_char(CrtScan *scan, void *dst, int index, int ch)
{
    if (!(scan->mode & 1)) return;
    if (scan->mode & 32) ((uint16_t *)dst)[index] = (uint16_t)ch;
    else ((uint8_t *)dst)[index] = (uint8_t)ch;
}

int crt_chars(CrtScan *scan, void *dst)
{
    int width = scan->width == -1 ? 1 : scan->width;
    int i = 0;
    while (i < width) {
        int ch = crt_next(scan);
        if (scan->mode & 2) break;
        store_char(scan,dst,i++,ch);
    }
    return i;
}

int crt_token(CrtScan *scan, void *dst)
{
    int skipped = 0, n = 0, ch;
    while (white(ch = crt_next(scan))) ++skipped;
    if (scan->mode & 2) return 0;
    if (scan->width-- == 0) {
        crt_return(ch,scan);
    } else {
        for (;;) {
            store_char(scan,dst,n++,ch);
            if (scan->width-- == 0) break;
            ch = crt_next(scan);
            if (scan->mode & 2) break;
            if (white(ch)) {
                crt_return(ch,scan);
                break;
            }
        }
    }
    if (n + skipped) store_char(scan,dst,n,0);
    return n + skipped;
}

/* 0042d840 for a preloaded FILE buffer. A refill is treated as end of
   input. In text mode a CR consumes one more byte, even when not an LF. */
static int buffered_byte(CrtFile *file)
{
    if (!file->count) {
        file->flags |= CRT_EOF;
        return -1;
    }
    --file->count;
    return *file->cursor++;
}

int crt_buffered_get(CrtFile *file)
{
    if (!(file->flags & CRT_READ)) {
        file->flags |= CRT_ERR;
        return -1;
    }
    int ch = buffered_byte(file);
    if (!(file->flags & 64)) {
        if (ch == 13) ch = buffered_byte(file);
        if (ch == 26) {
            file->flags |= CRT_EOF;
            return -1;
        }
    }
    return ch;
}
