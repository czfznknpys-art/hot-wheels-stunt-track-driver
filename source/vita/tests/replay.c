#include "app.h"
#include "bridge.h"
#include <stdio.h>
#include <string.h>
#ifdef VITA_TEST
unsigned int _newlib_heap_size_user=128*1024*1024;
const unsigned int sceUserMainThreadStackSize=4*1024*1024;
#define ROOT "ux0:data/STUNT"
#else
#define ROOT "."
#endif
static App a;
static uint32_t fb[960*544];
static FILE *logfile;
static int16_t sound[3200];
static int audible,clipped;
#define LOG(...) do{fprintf(logfile,__VA_ARGS__);fflush(logfile);}while(0)
#define CHECK(x) do{if(!(x)){LOG("FAIL line %d %s page %d choice %d\n",__LINE__,#x,a.page,a.choice);return 1;}}while(0)
static int input(unsigned held,unsigned pressed){
    int r=app_tick(&a,held,pressed,fb);
    app_mix(&a,sound);
    if(a.page!=PAUSED){
        int active=0;
        for(unsigned i=0;i<2*app_samples(&a);i++){
            active|=sound[i];
            clipped+=sound[i]==32767 || sound[i]==-32768;
        }
        audible+=active!=0;
    }
    return r;
}
#define TAP(key) CHECK(input(key,key))
int main(void){
    logfile=fopen(ROOT "/REPLAY.TXT","w");
    if(!logfile)return 2;
    CHECK(app_open(&a,ROOT) && a.page==INTRO);
    game_random_seed=1;
#ifdef EXTENDED
    int intro=0;
    while(a.page==INTRO && intro<2000){TAP(0);intro++;}
    LOG("Intro ticks %d\n",intro);
    CHECK(intro==1576 && a.page==TITLE);
    TAP(UI_DOWN);TAP(UI_OK);TAP(UI_OK);TAP(UI_OK);
    CHECK(a.page==DRIVING);
    for(int j=0;j<8000 && a.page==DRIVING;j++){TAP(0);}
    LOG("Time up %d limit %d\n",a.info[8],a.info[13]);
    CHECK(a.page==RESULT && !a.success && !a.save_error);
    TAP(UI_OK);CHECK(a.page==PRIX && a.stage==1);
    TAP(UI_BACK);TAP(UI_UP);TAP(UI_OK);CHECK(a.page==TRACKS);
    for(int i=1;i<=6;i++){CHECK(a.course==i);TAP(UI_RIGHT);}
    TAP(UI_TRIANGLE);CHECK(a.page==CARS && a.course==7);
    TAP(UI_OK);CHECK(a.page==DRIVING);
    for(int j=0;j<12000 && a.page==DRIVING;j++){CHECK(input(UI_OK,0));}
    CHECK(a.page==OUTRO);
    for(int t=0;t<100 && a.page==OUTRO;t++){TAP(0);}
    CHECK(a.outro_frames==25);
    LOG("Practice Wire time %d, full-scale %d\n",a.info[8],clipped);
    CHECK(a.page==RESULT && a.success && !a.save_error);
    TAP(UI_OK);CHECK(a.page==TITLE);
    TAP(UI_LEFT);CHECK(!input(UI_OK,UI_OK) && a.page==QUIT);
    LOG("Intro, timeout, retry, six tracks, Wire finish, exit PASS\n");
    app_close();fclose(logfile);return 0;
#endif
    TAP(0); TAP(UI_OK); CHECK(a.page==TITLE);
    TAP(UI_DOWN);TAP(UI_OK);
    const int times[]={66707,57361,50407,46178,75432,45635};
    for(int i=1;i<=6;i++){
        CHECK(a.page==PRIX && a.stage==i);
        TAP(UI_OK);CHECK(a.page==CARS);
        int model=i==1?1:12;
        for(int j=0;j<12 && a.car!=model;j++){TAP(UI_RIGHT);}
        CHECK(a.car==model);
        TAP(UI_OK);CHECK(a.page==DRIVING);
        for(int j=0;a.launching && j<900;j++){TAP(0);}
        CHECK(!a.launching && !a.gear);
        LOG("Stage %d car %d launched\n",i,model);
        char path[100];
        snprintf(path,sizeof path,ROOT "/stage%d.bin",i);
        FILE *file=fopen(path,"rb");CHECK(file);
        int mask,old=0;
        audible=clipped=0;
        while((mask=fgetc(file))!=EOF){
            int held=(mask&1?UI_LEFT:0)|(mask&2?UI_OK:0)|(mask&4?UI_DOWN:0)|
                     (mask&8?UI_RIGHT:0)|(mask&16?UI_L:0)|(mask&32?UI_R:0);
            CHECK(a.page==DRIVING && input(held,held&~old));
            if(a.page==DRIVING)CHECK(input(held,0));
            old=held;
        }
        fclose(file);
        const int tail[]={215,83,52,74,124,77};
        const int medals[]={2,2,1,1,1,1};
        CHECK(a.page==OUTRO);
        int frozen=a.info[8],crashes=a.info[9];
        for(int t=0;t<500 && a.page==OUTRO;t++){
            unsigned before=a.outro_frames;
            CHECK(a.page==OUTRO && a.info[8]==frozen && a.info[9]==crashes);
            TAP(0);
            CHECK(a.outro_frames-before<=1);
        }
        LOG("Decoded %u due %u ms\n",a.outro_frames,a.outro_due_ms);
        CHECK(a.outro_frames==(unsigned)tail[i-1]);
        CHECK(a.page==RESULT && a.medal==medals[i-1]);
        LOG("Outro frames %d medal %d crashes %d tricks %d\n",tail[i-1],a.medal,crashes,a.info[10]);
        for(int t=0;t<360;t++){TAP(0);}
        LOG("ticks %u time %d limit %d award %d audio frames %d\n",a.race_tick,a.info[8],a.info[13],a.award,audible);
        LOG("Full-scale samples %d\n",clipped);
        CHECK(a.page==RESULT && a.success && !a.save_error && a.info[8]==times[i-1] && audible>100);
        TAP(0);TAP(UI_OK);
    }
    CHECK(a.page==VICTORY);
    audible=0;
    for(int t=0;t<1530;t++){TAP(0);}
    LOG("Victory audio frames %d\n",audible);
    CHECK(audible>1000);
    TAP(UI_OK);CHECK(a.page==TITLE);
    Times saved=a.times;
    app_close();CHECK(app_open(&a,ROOT));
    /* The second startup reads the platform clock again. Replay the same seed. */
    game_random_seed=1;
    TAP(UI_OK);
    CHECK(!memcmp(&saved,&a.times,sizeof saved) && a.available[5]);
    LOG("Profile reloaded\n");
    TAP(UI_OK);TAP(UI_TRIANGLE);CHECK(a.page==CARS && a.course==7);
    TAP(UI_OK);CHECK(a.page==DRIVING);
    TAP(UI_START);CHECK(a.page==PAUSED);
    TAP(UI_DOWN);TAP(UI_OK);CHECK(a.page==DRIVING);
    TAP(UI_START);TAP(UI_UP);TAP(UI_OK);CHECK(a.page==TITLE);
    TAP(UI_UP);TAP(UI_UP);TAP(UI_OK);CHECK(a.page==CREDITS);TAP(UI_BACK);
    TAP(UI_UP);TAP(UI_OK);CHECK(a.page==SLOTS);
    for(int k=0;k<4;k++){
        if(k==1||k==3){TAP(UI_RIGHT);}
        if(k==2){TAP(UI_DOWN);}
        TAP(UI_OK);CHECK(a.page==EDITOR && a.garage.count==1);
        TAP(UI_OK);CHECK(a.garage.count==2);TAP(UI_SQUARE);CHECK(a.garage.count==1);
        TAP(UI_OK);TAP(UI_START);CHECK(a.page==CARS);
        TAP(UI_BACK);TAP(UI_BACK);TAP(UI_OK);CHECK(a.page==EDITOR && a.garage.count==2);
        TAP(UI_BACK);
    }
    TAP(UI_OK);TAP(UI_START);TAP(UI_OK);CHECK(a.page==DRIVING);
    for(int t=0;t<900 && a.page==DRIVING;t++){CHECK(input(UI_OK,0));}
    CHECK(a.page==RESULT && a.success && !a.save_error);
    LOG("Wire, pause, restart, credits, four slots and custom finish %d ms PASS\n",a.info[8]);
    app_close();fclose(logfile);
    return 0;
}
