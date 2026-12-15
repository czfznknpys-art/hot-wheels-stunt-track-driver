#include "prompts.h"
/* Local trophies. Keep the original profile and its checksum unchanged. */
#pragma once
#include "app.h"
#include <stdio.h>
#include <string.h>

typedef struct { unsigned tricks, wins, gold, wire; } TrophyBook;
static TrophyBook book;
static int shelf, trophy_error;
static unsigned notices, notice_ticks, current_notice;
static const char *const names_t[]={"FIRST GEAR","AIRBORNE","STUNT MASTER","TRACK CHAMPION","GOLD RUSH","OFF THE GRID"};
static const char *const grade_t[]={"BRONZE","BRONZE","SILVER","GOLD","GOLD","PLATINUM"};
static unsigned earned(TrophyBook b){
    return (!!b.wins) | ((b.tricks>0)<<1) | ((b.tricks>=50)<<2) |
           (((b.wins&63)==63)<<3) | ((b.gold==127)<<4) | (!!b.wire<<5);
}
static TrophyBook record_race(TrophyBook b,const App *a){
    if(a->available[5])b.wire=1;
    if(!a->success || a->mode==CUSTOM || a->course<1 || a->course>7)return b;
    unsigned bit=1u<<(a->course-1);
    b.wins|=bit;
    if(a->medal==1)b.gold|=bit;
    if(a->info[10]>0){
        unsigned n=(unsigned)a->info[10];
        b.tricks+=n>50-b.tricks?50-b.tricks:n;
    }
    return b;
}
static int trophy_path(char *s,unsigned slot){
    int n=snprintf(s,512,"%s/SAVES/TROPHY%u.VIT",root_path,slot);
    return n>0 && n<512;
}
static int read_book(unsigned slot,TrophyBook *out){
    char path[512];unsigned char d[12];
    if(!trophy_path(path,slot))return 0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    size_t n=fread(d,1,sizeof d,f);fclose(f);
    if(n!=sizeof d || memcmp(d,"TRP1",4))return 0;
    for(int i=4;i<8;i++)if((d[i]^d[i+4])!=255)return 0;
    if(d[4]>50 || d[5]>127 || (d[6]&~d[5]) || d[7]>1)return 0;
    *out=(TrophyBook){d[4],d[5],d[6],d[7]};return 1;
}
/* Each snapshot contains all previous progress. Keep the newest valid one. */
static unsigned next_book;
static void store_book(TrophyBook b){
    notices|=earned(b)&~earned(book);
    book=b;trophy_error=1;
    unsigned char d[12]={'T','R','P','1',b.tricks,b.wins,b.gold,b.wire};
    for(int i=4;i<8;i++)d[i+4]=~d[i];
    char path[512];
    if(!trophy_path(path,next_book))return;
    FILE *f=fopen(path,"wb");
    if(!f)return;
    size_t n=fwrite(d,1,sizeof d,f);
    TrophyBook check;
    if(fclose(f) || n!=sizeof d || !read_book(next_book,&check) ||
       check.tricks!=b.tricks || check.gold!=b.gold || check.wins!=b.wins || check.wire!=b.wire)return;
    next_book^=1;trophy_error=0;
}
static void load_book(const App *a){
    book=(TrophyBook){0};shelf=trophy_error=0;notices=notice_ticks=next_book=0;
    for(unsigned i=0;i<2;i++){
        TrophyBook t;
        if(!read_book(i,&t))continue;
        if(t.tricks>=book.tricks && (t.wins|book.wins)==t.wins &&
           (t.gold|book.gold)==t.gold && t.wire>=book.wire){book=t;next_book=i^1;}
    }
    if(a->available[5] && !book.wire){TrophyBook b=book;b.wire=1;store_book(b);}
}
static void trophy_bar(int y,int h,uint32_t c){
    for(int j=y;j<y+h;j++)for(int x=20;x<620;x++)canvas[j*640+x]=c;
}
static void show_book(const App *a){
    const uint32_t white=0xffffffff,gold=0xff41ddff,navy=0xff281708,ice=0xffffe5a0;
    char line[60];
    if(shelf){
        for(int i=0;i<640*480;i++)canvas[i]=navy;
        const char *goals[]={"FINISH A RACE","LAND A STUNT","LAND 50 STUNTS","FINISH ALL SIX MAIN TRACKS","GOLD ON ALL SEVEN TRACKS","UNLOCK WIRE"};
        unsigned mask=earned(book);
        snprintf(line,sizeof line,"TROPHIES   %d / 6",__builtin_popcount(mask));
        text_at(line,320,26,3,gold);
        for(int i=0;i<6;i++){
            int y=60+52*i,won=mask&(1u<<i);
            trophy_bar(y-13,45,won?0xff573620:0xff382514);
            snprintf(line,sizeof line,"%s   %s   %s",grade_t[i],names_t[i],won?"EARNED":"LOCKED");
            text_at(line,320,y,2,won?(i==5?ice:gold):white);
            if(i==2)snprintf(line,sizeof line,"%s   %u / 50",goals[i],book.tricks);
            else snprintf(line,sizeof line,"%s",goals[i]);
            text_at(line,320,y+20,2,ice);
        }
        const char *courses[]={"HOUSE","TOYS","ATRIUM","ATTIC","SAND","BASE","WIRE"};
        for(int i=0;i<7;i++){
            int x=62+i*86;
            text_at(courses[i],x,382,2,white);
            text_at(book.gold&(1u<<i)?"GOLD":"-",x,406,2,gold);
        }
        text_at(trophy_error?"TROPHY SAVE FAILED":PROMPT_CLOSE,320,451,2,white);
        return;
    }
    if(a->page!=RESULT && a->page!=TITLE && a->page!=VICTORY)return;
#if !defined(__vita__) && !defined(TEST_VITA_MENU)
    if(a->page==TITLE){
        for(int y=2;y<25;y++)for(int x=183;x<457;x++)canvas[y*640+x]=navy;
        text_at(PROMPT_SHELF,320,14,2,ice);
    }
#endif
    if(!notice_ticks && notices){
        current_notice=31u-__builtin_clz(notices);
        notices&=~(1u<<current_notice);notice_ticks=90;
    }
    if(notice_ticks){
        notice_ticks--;
        trophy_bar(34,34,navy);
        snprintf(line,sizeof line,"%s TROPHY   %s",grade_t[current_notice],names_t[current_notice]);
        text_at(line,320,52,2,current_notice==5?ice:gold);
    }
}
