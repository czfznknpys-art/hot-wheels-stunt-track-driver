#ifndef STUNT_RECOVERY_RUNTIME_H
#define STUNT_RECOVERY_RUNTIME_H
#include "support.h"

typedef struct {
    uint8_t count, kind;
    int16_t original[3][4], projected[3][4];
    uint8_t attributes[18];
    float coordinate[3][4];
    float offset[3];
} Geometry;
void make_face(Geometry *,const float *,int);
void marker_triangle(Geometry *,int,int,int);
void shade_table(uint8_t *,const uint8_t *,int,int);
uint8_t *shade_range(uint8_t *,const uint8_t *,int,int,int,int,int,int);
void contrast_rgb(int *,int);
int stream_seek(BufferedFile *,int,int,int (*tell)(int),int (*seek)(int,int,int));
void pure_virtual(int *,void (*)(const char *,int));
char *copy_text(char *,const char *);
size_t text_length(const char *);
void *fill_bytes(void *,int,size_t);
int format_string(char *,const char *,...);
typedef struct FileNode {
    struct FileNode *next;
    BufferedFile *file;
} FileNode;
typedef struct {
    FileNode *active, *available;
    int (*open)(const char *,unsigned,int,int);
    int (*close)(int);
    int (*tell)(int);
    int (*seek)(int,int,int);
    void (*remove_temp)(BufferedFile *);
    void (*release)(BufferedFile *);
    void (*prepare)(BufferedFile *);
    BufferedFile *(*allocate)(void);
    unsigned (*mode)(const char *);
} FileSystem;
BufferedFile *open_descriptor(FileSystem *,BufferedFile *,const char *,int,unsigned,int);
BufferedFile *open_shared(FileSystem *,const char *,const char *,int);
BufferedFile *open_binary_file(FileSystem *,const char *,const char *);
BufferedFile *reuse_stream(FileSystem *,BufferedFile *);
BufferedFile *reopen_file(FileSystem *,BufferedFile *,const char *,const char *);
int finish_stream(FileSystem *,BufferedFile *,int);
int discard_stream(FileSystem *,BufferedFile *,int);
int close_registered(FileSystem *,BufferedFile *);

typedef struct Arena {
    uintptr_t start;
    struct Arena *next;
    unsigned largest;
} Arena;
typedef struct {
    Arena *first, *current, *last_free;
    unsigned max_skipped;
    int busy;
    void *(*take)(Arena *,unsigned);
    void (*put)(Arena *,void *);
    int (*grow)(unsigned);
    int (*retry)(unsigned);
} Heap;
void *heap_take(Heap *,unsigned);
void heap_return(Heap *,void *);
#endif
