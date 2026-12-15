#include "decode.h"
#include <inttypes.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

static void orient(Garage *g,int direction)
{
    g->orientation=direction;
    for(unsigned i=0;i<16;i++) g->items[i].orientation=direction;
}

static void clear(Garage *g)
{
    memset(g->course,0,sizeof g->course);
    orient(g,0);
    g->count=g->scroll_x=g->scroll_y=0;
    g->x=g->start_x;
    g->y=g->start_y;
}

/* Data binding for the English retail executable's DGROUP. */
int garage_init(Garage *g,const uint8_t *exe,size_t length)
{
    if(!g || !exe || length<0x75400) return 0;
    const uint8_t *base=exe+0x2b800;
    *g=(Garage){0};
    g->start_x=stunt_read_i32(base+0x45454);
    g->start_y=stunt_read_i32(base+0x45458);
    for(unsigned i=0;i<16;i++) {
        const uint8_t *def=base+0x47848+48*i;
        uint32_t address=stunt_read32(def+44);
        if(address<0x440000 || address>0x489c00-176) return 0;
        if(!garage_decode_piece(g->items+i,def,base+(address-0x440000))) return 0;
    }
    clear(g);
    return 1;
}

static const Connection *shape(const Garage *g,const Placed *p)
{
    return &g->items[p->kind].shapes[p->orientation];
}

/* Advance one coordinate modulo 2^32, just as the original ADD/SUB do. */
static int32_t connect_at(int32_t base, int32_t out, int32_t in)
{
    return stunt_signed32((uint32_t)base + (uint32_t)out - (uint32_t)in);
}

/* 424e68. The original also calls this when the new endpoint fails
   the map test, before incrementing the count of placed pieces. */
void garage_undo(Garage *g)
{
    if(!g->count) return;
    Placed *p=g->course+--g->count;
    if(!g->count) {
        g->x=g->start_x;
        g->y=g->start_y;
    } else {
        const Connection *prev=shape(g,p-1),*now=shape(g,p);
        g->x=connect_at(g->x,now->in_x,prev->out_x);
        g->y=connect_at(g->y,now->in_y,prev->out_y);
    }
    p->x=g->x;
    p->y=g->y;
    g->dirty=1;
    orient(g,p->orientation);
}

/* 42189c */
int garage_add(Garage *g,unsigned kind)
{
    if(kind>=16 || g->count>=256) return 0;
    Placed *p=g->course+g->count;
    *p=(Placed){(int32_t)kind,g->start_x,g->start_y,g->items[kind].orientation};
    const Connection *now=shape(g,p);
    if(g->count) {
        const Connection *prev=shape(g,p-1);
        int32_t x=connect_at(g->x,prev->out_x,now->in_x);
        int32_t y=connect_at(g->y,prev->out_y,now->in_y);
        int32_t ex=connect_at(x,now->out_x,now->in_x);
        int32_t ey=connect_at(y,now->out_y,now->in_y);
        size_t index=(size_t)ey*640+(size_t)ex;
        if(g->mask && (ex<0 || ex>640 || ey<0 || ey>480 ||
                       index>=g->mask_length || !g->mask[index])) {
            garage_undo(g);
            return 0;
        }
        p->x=g->x=x;
        p->y=g->y=y;
    }
    if(now->next!=g->orientation && now->next!=99) {
        p->orientation=g->orientation;
        orient(g,shape(g,p)->next);
    }
    g->count++;
    return 1;
}

/* 4210f8. The caller provides the contents of saves/track%d.dat. */
int garage_load(Garage *g,const char *text,size_t length)
{
    clear(g);
    if(!text) return 0;
    while(length) {
        char line[80];
        size_t n=0;
        while(length && n<79) {
            char ch=*text++;
            --length;
            if(ch=='\n') break;
            line[n++]=ch;
        }
        line[n]=0;
        long id=strtol(line,NULL,10);
        if(id<0 || id>=16) return 0;
        garage_add(g,(unsigned)id);
    }
    return 1;
}

/* 421218 and 424f84 use Watcom text streams. Emit on-disc CRLFs. */
size_t garage_save(const Garage *g,char *text,size_t capacity)
{
    size_t used=0;
    for(int i=0;i<g->count;i++) {
        char line[16];
        size_t n=(size_t)snprintf(line,sizeof line,"%" PRId32 "\r\n",g->course[i].kind);
        if(!text || n>capacity-used) return 0;
        memcpy(text+used,line,n);
        used+=n;
    }
    return used;
}

size_t garage_save_clear(Garage *g,char *text,size_t capacity)
{
    size_t used=garage_save(g,text,capacity);
    clear(g);
    return used;
}

/* 41c450. Requires a fresh JAM stream. With a full SCN cache playback
   still reads and presents the first frame once. */
int garage_scan(GarageScan *scan,Jam *j,const uint8_t *cache,size_t length,
                GarageNotify notify,void *context)
{
    if(!j || !scan || j->frames>=2048) return 0;
    int cached=cache && length>=8192;
    if(cache) {
        size_t words=cached?2048:length/4;
        for(size_t i=0;i<words;i++) j->offsets[i]=stunt_read32(cache+4*i);
    }
    *scan=(GarageScan){.message="SCANNING TRACK!"};
    do {
        if(notify) notify(context,GARAGE_POLL,j);
        unsigned frame=scan->frame++;
        scan->ready=1;
        if(frame==j->frames) {
            /* Watcom records the final attempted position before EOF. */
            j->offsets[frame]=(uint32_t)j->cursor;
            j->cursor=16;
            break;
        }
        if(!jam_read(j,JAM_INDEX,frame)) break;
        if(notify) {
            notify(context,GARAGE_PALETTE,j);
            if(!(scan->frame&7) || cached) notify(context,GARAGE_PRESENT,j);
            notify(context,GARAGE_POLL,j);
        }
    } while(!cached);
    if(!cached && notify) notify(context,GARAGE_WRITE,j);
    return 1;
}

/* 4296b8 */
int garage_frame(Jam *j,unsigned mode,unsigned frame)
{
    return jam_read(j,mode==1?JAM_SEEK:JAM_INDEX,frame);
}
