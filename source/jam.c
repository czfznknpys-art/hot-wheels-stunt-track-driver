#include "jam.h"
#include <string.h>

static uint32_t word(const uint8_t *p) {
    return p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}

/* 0041338c. Storage is supplied by the caller instead of the Watcom heap. */
int jam_open(Jam *j, const uint8_t *data, size_t len, uint8_t *buffers, size_t capacity) {
    if (!j || !data || !buffers || len < 16 || len > UINT32_MAX || memcmp(data,"JAM\0",4)) return 0;
    uint32_t w=word(data+4), h=word(data+8), n=word(data+12);
    if (!w || !h || w > capacity/2/h || !n || n>4096) return 0;
    memset(j,0,sizeof *j);
    j->data=data;
    j->length=len;
    j->cursor=16;
    j->width=w;
    j->height=h;
    j->frames=n;
    j->slot[0]=buffers;
    j->slot[1]=buffers+(size_t)w*h;
    memset(buffers,0,2*(size_t)w*h);
    return 1;
}

/* 00432070, 0043208c. The end of the protected range is exclusive. */
void jam_clear_mask(Jam *j) { memset(j->mask,0,sizeof j->mask); }
int jam_mask_range(Jam *j, unsigned first, unsigned end) {
    if (end>256 || first>end) return 0;
    memset(j->mask+first,1,end-first);
    return 1;
}

/* Combines the two setup calls at 00429aa0 and 00429aaa.
   00432020 preserves the previous floor when selecting masked updates. */
int jam_set_reservation(Jam *j, unsigned n) {
    if (n>192) return 0;
    j->reserved=n;
    jam_clear_mask(j);
    if (n>=80) return jam_mask_range(j,n-32,n-1);
    j->first_column=n;
    return 1;
}

/* 004320ac. Type 3 carries a 16-byte subheader then 16 rows. */
static int load_lookup(Jam *j, const uint8_t *p, size_t len) {
    if (len<16) return 0;
    uint32_t stride=word(p+4), start=word(p+12);
    if (start>256 || stride>256-start || len-16<16*stride) return 0;
    p+=16;
    for (unsigned row=0; row<16; ++row, p+=stride)
        for (unsigned x=0; x<stride; ++x) {
            unsigned col=start+x;
            if (col>=j->first_column && !j->mask[col]) j->lookup[row][col]=p[x];
        }
    return 1;
}

/* 00410011 and 0041009f. Both formats consume flags low bit first. */
static int decode(const uint8_t *p, size_t len, uint8_t *out,
                  const uint8_t *previous, size_t size, uint32_t mode) {
    if (mode==2) {
        if (len<size) return 0;
        memcpy(out,p,size);
        return 1;
    }
    if (mode>1) return 0;
    size_t pos=0;
    while (pos<size) {
        if (len<4) return 0;
        uint32_t flags=word(p);
        p+=4;
        len-=4;
        for (unsigned bit=0; bit<32 && pos<size; ++bit, flags>>=1) {
            if (flags&1) {
                if (!len) return 0;
                out[pos++]=*p++;
                --len;
            } else {
                if (len<2) return 0;
                unsigned token=p[0]+256u*p[1];
                p+=2;
                len-=2;
                unsigned count=3+(token>>11);
                int delta=(int)(token&2047)-(mode ? 2081 : 1024);
                if (count>size-pos) return 0;
                if (delta<0 && pos<(size_t)-delta) return 0;
                if (delta>0 && (size_t)delta>size-pos-count) return 0;
                size_t from=delta<0 ? pos-(size_t)-delta : pos+(size_t)delta;
                /* Minimum history distance equals the longest run (34). */
                memcpy(out+pos,(mode ? out : previous)+from,count);
                pos+=count;
            }
        }
    }
    return 1;
}

static int palette(Jam *j, JamMode mode, const uint8_t *p, unsigned n) {
    if (n>768) return 0;
    if (mode==JAM_ALTERNATE) {
        memcpy(j->rgb,p,n);
    } else {
        if (n<768) memcpy(j->rgb+768-n,p,n);
        else {
            unsigned first=3*j->reserved+(mode==JAM_SEEK ? 192 : 0);
            memcpy(j->rgb+first,p+first,768-first);
        }
        if (mode==JAM_INDEX) memset(j->rgb,0,3);
    }
    return 1;
}

/* 00413480, 0041361c and 00413874. Iterate the original tail recursion.
   The indexed reader replaces the offset on every recursive call. */
int jam_read(Jam *j, JamMode mode, unsigned index) {
    if (index>=j->frames || (unsigned)mode>JAM_SEEK) return 0;
    if (mode==JAM_SEEK) {
        if (j->offsets[index]<16) return 0;
        j->cursor=j->offsets[index];
    }
    for (;;) {
        if (mode==JAM_INDEX) j->offsets[index]=(uint32_t)j->cursor;
        if (j->cursor>j->length || j->length-j->cursor<16) break;
        const uint8_t *head=j->data+j->cursor, *p=head+16;
        uint32_t kind=word(head), codec=word(head+4), total=word(head+8), n=word(head+12);
        if (total<16 || total>j->length-j->cursor) break;
        j->cursor+=total;
        if (kind==0) {
            unsigned slot=mode==JAM_ALTERNATE ? index&1 : 0;
            if (n!=(size_t)j->width*j->height) return 0;
#ifdef __EMSCRIPTEN__
            /* Hosted preview. Expand one palette index per 3x3 block. */
            if (codec == 0x33424557u) {
                unsigned stride=(j->width+2)/3;
                if (total-16 != stride*((j->height+2)/3)) return 0;
                for (unsigned y=0; y<j->height; ++y)
                    for (unsigned x=0; x<j->width; ++x)
                        j->slot[slot][y*j->width+x]=p[y/3*stride+x/3];
                return 1;
            }
#endif
            return decode(p,total-16,j->slot[slot],j->slot[slot^1],n,codec);
        }
        if (kind==2) {
            if (n>total-16 || !palette(j,mode,p,n)) return 0;
        } else if (kind==3 && mode!=JAM_ALTERNATE) {
            if (!load_lookup(j,p,total-16)) return 0;
        } else return 0;
        if (mode==JAM_SEEK) mode=JAM_INDEX;
    }
    j->cursor=16;
    return 0;
}
