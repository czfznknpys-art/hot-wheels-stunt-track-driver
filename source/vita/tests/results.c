/* Synthetic boundary cases. Run in a disposable copy of prepared data. */
#include "app.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef VITA_TEST
unsigned int _newlib_heap_size_user=128*1024*1024;
const unsigned int sceUserMainThreadStackSize=4*1024*1024;
#define ROOT "ux0:data/STUNT"
#else
#define ROOT "."
#endif
static App game;
static uint32_t fb[960*544];
static uint32_t sample(int x,int y,int w,int h){
    uint32_t hash=1;
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)hash=hash*33+canvas[j*640+i];
    return hash;
}
static void draw(unsigned tick) {
    game.tick=tick;
    assert(app_tick(&game,0,0,fb));
#ifdef SAVE_FRAMES
    if(tick!=0 && tick!=360 && tick!=660 && tick!=690)return;
    char path[100];
    snprintf(path,sizeof path,"test%d-%u.rgba",game.medal,tick);
    FILE *f=fopen(path,"wb");assert(f);fwrite(fb,1,sizeof fb,f);fclose(f);
#endif
}
int main(void){
    FILE *logfile=fopen(ROOT "/RESULTS.TXT","w");
    assert(logfile && app_open(&game,ROOT));
    game_random_seed=1;
    assert(app_tick(&game,UI_OK,UI_OK,fb));
    assert(game.page==TITLE);
    int sec[]={63,66,69,99};
    int medals[]={1,2,3,0};
    uint32_t badges[4];
    for(int i=0;i<4;i++){
        game.page=RESULT;game.mode=PRACTICE;game.course=1;game.success=1;
        for(int j=0;j<5;j++)game.times.group[1][j].time=63+4*j;
        game.info[8]=1000*sec[i];game.info[13]=75000;
        game.info[9]=i==3?6:2;game.info[10]=i==0?50:13;
        assert(profile_finish(&game,0,0,0,0,0));
        assert(game.medal==medals[i]);
        draw(0);
        badges[i]=sample(470,10,160,136);
        for(int k=0;k<i;k++)assert(badges[i]!=badges[k]);
        uint32_t crashes=sample(200,312,318,43);
        /* The particle list evolves on each result frame. */
        if(!i){
            for(unsigned tick=1; tick<=660; tick++)draw(tick);
        }else{draw(360);draw(660);}
        assert(crashes!=sample(200,312,318,43));
        if(!i){
            uint32_t sky=sample(0,0,640,155);
            for(unsigned tick=661; tick<=690; tick++)draw(tick);
            fprintf(logfile,"Sky %08x %08x\n",(unsigned)sky,(unsigned)sample(0,0,640,155));
            assert(sky!=sample(0,0,640,155));
            assert(app_tick(&game,UI_OK,UI_OK,fb));
            assert(game.page==RESULT);
            assert(sample(470,10,160,136)==badges[0]);
            assert(app_tick(&game,UI_OK,UI_OK,fb));
            assert(game.page==TITLE);
        }
        fprintf(logfile,"time %d medal %d tricks %d crashes %d PASS\n",sec[i],game.medal,game.info[10],game.info[9]);
    }
    fclose(logfile);
    app_close();
    return 0;
}
