#ifndef STUNT_GARAGE_H
#define STUNT_GARAGE_H
#include "../jam.h"

typedef struct {
    int32_t x,y,unk0,unk1,in_x,in_y,out_x,out_y,offset_x,offset_y,next;
} Connection;
typedef struct {
    char name[32];
    int32_t sprite,orientation;
    float seconds;
    Connection shapes[4];
} Piece;
typedef struct {
    int32_t kind,x,y,orientation;
} Placed;
typedef struct {
    Piece items[16];
    Placed course[256];
    int32_t start_x,start_y,x,y,orientation,count,dirty,scroll_x,scroll_y;
    const uint8_t *mask;
    size_t mask_length;
} Garage;

int garage_init(Garage *,const uint8_t *exe,size_t length);
int garage_add(Garage *,unsigned kind);
void garage_undo(Garage *);
int garage_load(Garage *,const char *text,size_t length);
size_t garage_save(const Garage *,char *text,size_t capacity);
size_t garage_save_clear(Garage *,char *text,size_t capacity);

enum GarageEvent { GARAGE_POLL, GARAGE_PALETTE, GARAGE_PRESENT, GARAGE_WRITE };
typedef void (*GarageNotify)(void *,enum GarageEvent,const Jam *);
typedef struct {
    uint32_t frame,ready;
    char message[32];
} GarageScan;
int garage_scan(GarageScan *,Jam *,const uint8_t *cache,size_t length,GarageNotify,void *);
int garage_frame(Jam *,unsigned mode,unsigned frame);
#endif
