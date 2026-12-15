#include "prompts.h"
#include "credit.h"
#include "difficulty.h"
#include "../../stream/live.h"
#include "../../tuning/tuning.h"
#include <stdio.h>

#define GOLD 0xff26e9ffu
#define WHITE 0xfffefaf8u
#define NAVY 0xff271308u
#define RED 0xff1426cbu

/* Continue the disc artwork's name and role columns at x=214 and 316. */
static void port_credit(void)
{
    for (int pass=0; pass<2; ++pass) {
        int shift=pass?0:2;
        for (int y=0; y<14; ++y) for (int x=0; x<300; ++x) {
            unsigned a=(credit_ink[y][x/2] >> ((x&1)?0:4)) & 15;
            if (!a) continue;
            if (!pass) a=a*2/3;
            uint32_t *pixel=&canvas[(y+390+shift)*640+213+x+shift];
            unsigned color=0xff000000u;
            for (int bit=0; bit<24; bit+=8) {
                unsigned bg=(*pixel>>bit)&255;
                color|=((bg*(15-a)+(pass?255:24)*a)/15)<<bit;
            }
            *pixel=color;
        }
    }
}

static const char *const course_name[] = {
    "HOUSE", "TOYS", "ATRIUM", "ATTIC", "SAND", "BASEMENT", "WIRE"
};

static void rect(int x, int y, int w, int h, uint32_t color)
{
    for (int j = y; j < y+h; ++j)
        for (int i = x; i < x+w; ++i)
            if ((unsigned)i < 640 && (unsigned)j < 480)
                canvas[j*640+i] = color;
}

static void label(const char *name, int x, int y, int selected)
{
    if (touch_layout()) {
        if((name[0]=='X'||name[0]=='O') && name[1]==' ')name+=3;
    }
    text_at(name, x+2, y+2, 2, NAVY);
    text_at(name, x, y, 2, selected ? GOLD : WHITE);
}

/* Opaque backing keeps small text legible against bright disc artwork. */
static void ribbon(const char *s,int x,int y,int half,int selected)
{
    rect(x-half,y-14,2*half,27,NAVY);
    rect(x-half,y+12,2*half,2,selected?GOLD:RED);
    label(s,x,y,selected);
}

static void controls(const char *back, const char *go, const char *prompt)
{
    sprite(back, 0, 50, 426);
    sprite(go, 0, 585, 426);
    if (touch_layout()) {
        (void)prompt;
        label("TAP TO SELECT",320,455,1);
    } else {
        label(prompt, 320, 455, 1);
    }
}

static void title(const App *a)
{
#if !defined(STUNT_MAC) && !defined(STUNT_WINDOWS)
    static const char *const options[] = {
        "PRACTICE", "GRAND PRIX", "BUILD A TRACK", "CREDITS", "EXIT", "SETTINGS", "TROPHIES"
    };
#endif
    background("HWTITLE");
    sprite("TITL_TRO", a->choice == 1, 552, 102);
    sprite("TITL_TRK", a->choice == 2, 548, 268);
    sprite("TITL_FLG", a->choice == 0, 530, 400);
#if defined(__vita__) || defined(TEST_VITA_MENU)
    sprite("EXIT",a->choice==4,DOOR_X,DOOR_Y);
    for(int row=0;row<3;row++){
        int id=title_order[3+row],chosen=a->choice==id;
        int y=SETTINGS_Y+row*TITLE_STEP;
        label(options[id],SETTINGS_X+SETTINGS_W/2,y+SETTINGS_H/2,chosen);
    }
    label("GRAND PRIX",547,188,a->choice==1);
    label("BUILD A TRACK",546,334,a->choice==2);
    label("PRACTICE",541,463,a->choice==0);
    if(a->choice==4)label("EXIT",143,451,1);
#else
    if (touch_layout()) {
        rect(1,409,87,58,NAVY);
        label("CREDITS",44,438,a->choice==3);
    } else {
        sprite("EXIT", a->choice == 4, 52, 436);
    }
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
    label("GRAND PRIX",547,188,a->choice==1);
    label("BUILD A TRACK",546,334,a->choice==2);
    label("PRACTICE",541,463,a->choice==0);
    label("CREDITS",57,352,a->choice==3);
    if(a->choice==4)label("EXIT",87,451,1);
#else
    rect(89, 381, 348, 54, NAVY);
    rect(89, 381, 348, 3, GOLD);
    text_at(options[a->choice], 263, 409, 3, GOLD);
    if (touch_layout()) {
        ribbon("GRAND PRIX",547,168,71,a->choice==1);
        ribbon("BUILD A TRACK",540,330,85,a->choice==2);
        ribbon("PRACTICE",533,461,61,a->choice==0);
        label("TAP A MODE TO PLAY",263,455,0);
    } else {
        label(PROMPT_TITLE, 263, 455, 0);
    }
#endif
#endif
}

static void tracks(const App *a)
{
    static const int xy[][2] = {
        {175,214}, {317,215}, {458,214}, {175,327}, {317,324}, {458,325}
    };
    static const char *const art[] = {
        "SELTR_01", "SELTR_02", "SELTR_03", "SELTR_04", "SELTR_05", "SELTR_06"
    };
    background("SELECTTR");
    for (int i = 0; i < 6; ++i) {
        int frame = i == a->choice ? 2 : 0;
        if (!a->available[i] && frames(art[i]) > 3)
            frame = 3;
        sprite(art[i], frame, xy[i][0], xy[i][1]);
    }
    if (a->available[5])
        ribbon(PROMPT_WIRE, 320, 126, 114, 1);
    text_at(course_name[a->choice], 321, 409, 3, GOLD);
    controls("SELTR_ST", "SELTR_GO", a->available[a->choice] ? PROMPT_TRACK : "LOCKED");
}

static void prix(const App *a)
{
    static const int xy[][2] = {
        {175,179}, {319,193}, {254,291}, {108,311}, {230,390}, {376,414}
    };
    static const char *const art[] = {
        "PRIX_0", "PRIX_1", "PRIX_2", "PRIX_3", "PRIX_4", "PRIX_5"
    };
    background("GRANDPRX");
    for (int i = 0; i < 6; ++i) {
        int x = xy[i][0], y = xy[i][1];
        if (a->stage == i+1)
            rect(x-55, y-43, 110, 86, GOLD);
        int frame = a->stage > i+1 ? 1 : 0;
        if (a->stage < i+1 && !a->available[i] && frames(art[i]) > 2)
            frame = 2;
        sprite(art[i], frame, x, y);
        if (a->stage > i+1) {
            char time[24];
            snprintf(time, sizeof time, "%u:%02u", a->seconds[i]/60, a->seconds[i]%60);
            ribbon(time,x,y,33,1);
        }
    }
    if (a->stage >= 1 && a->stage <= 6) {
        char stage[32];
        snprintf(stage,sizeof stage,"%d/6  %s",a->stage,course_name[a->stage-1]);
        ribbon(stage,321,120,93,1);
    }
    if (touch_layout()) {
        label("BACK",53,369,0);
    } else {
        label(PROMPT_BACK, 53, 369, 0);
    }
    sprite("PRIX_STP", 0, 50, 426);
    sprite("PRIX_GO", 0, 585, 426);
    if (touch_layout()) {
        label("NEXT",546,368,1);
    } else {
        label(PROMPT_NEXT, 546, 368, 1);
    }
}

static void cars(const App *a)
{
    background("SELECTCR");
    for (int i = 0; i < 12; ++i) {
        const WheelSlot *slot = &a->wheel[i];
        if (slot->enabled)
            sprite("SELCARS", slot->frame, slot->x, slot->y);
    }
    const WheelSlot *chosen = &a->wheel[a->choice];
    char number[24];
    snprintf(number, sizeof number, "%02u", (unsigned)chosen->model);
    text_at(number, 465, 255, 2, GOLD);
    if (chosen->enabled) {
        Race tuning = {0};
        tune_car(&tuning, chosen->model);
        int bars[] = {tuning.top*12/(125*256), tuning.thrust*12/512, tuning.max_rate*12/640};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < bars[i]; ++j)
                rect(170+j*10, 368+39*i, 8, 12, j < 8 ? GOLD : RED);
        ribbon(number,158,334,30,1);
    } else {
        text_at("LOCKED", 158, 244, 3, GOLD);
    }
    sprite("SELC_ST", 0, 50, 426);
    sprite("SELC_GO", 0, 585, 426);
    if (touch_layout()) {
        label("TAP CAR   RACE >",420,429,1);
    } else {
        label(PROMPT_CAR, 423, 429, 1);
    }
}

static void slots(const App *a)
{
    background("SELEDIT");
    for (int i = 0; i < 4; ++i) {
        int x = 210 + 221*(i%2), y = 193 + 170*(i/2);
        sprite("THMNL", a->choice == i, x, y);
        sprite("SELEDIT", 3*i + (a->choice == i), x, y);
    }
    controls("STOP", "GO", PROMPT_SLOT);
}

static void pause_menu(const App *a)
{
    static const char *const options[] = {"RESUME", "RESTART", "QUIT TO TITLE"};
    background("GARAGE");
    rect(145, 134, 350, 221, NAVY);
    rect(145, 134, 350, 4, GOLD);
    text_at("PAUSED", 320, 176, 4, GOLD);
    for (int i = 0; i < 3; ++i) {
        int y = 230 + 43*i;
        if (a->choice == i)
            rect(165, y-17, 310, 34, RED);
        label(options[i], 320, y, i == a->choice);
    }
}

/* 00422278, 004224c8, 0042271c and 004239cc. Compare against
   elapsed milliseconds so 350/250 ms intervals do not drift at 30 Hz. */
static void result_clock(int seconds,int x,int y,int bank)
{
    if(seconds<0 || seconds>599)seconds=599;
    sprite("CON_FON",bank+seconds/60,x,y);
    sprite("CON_FON",bank+10,x+11,y+1);
    sprite("CON_FON",bank+seconds/10%6,x+20,y);
    sprite("CON_FON",bank+seconds%10,x+30,y);
}

static void result_number(int value,int y)
{
    rect(131,y-10,45,20,NAVY);
    if(value>=100)sprite("CON_FON",value/100%10,141,y);
    sprite("CON_FON",value/10%10,152,y);
    sprite("CON_FON",value%10,164,y);
}

#include "particles.inc"

static void result(const App *a)
{
    static const char *const medal[]={"CONGRATF","CONGRATG","CONGRATS","CONGRATB"};
    static const int crash_ms[]={752,1009,1144,1656,2380};
    static const int podium[]={212,312,417};
    int ms=(int)((uint64_t)a->tick*1000/60);
    int prev=a->tick?(int)((uint64_t)(a->tick-1)*1000/60):-1;
    if(!a->tick)reset_fireworks();
    int group=a->mode==CUSTOM?8+a->slot:a->course;
    int crashes=a->info[9],tricks=a->info[10];
    if(tricks<0)tricks=0;
    if(tricks>500)tricks=500;
    /* 00420758 uses the truck only for six or more unplaced crashes. */
    if(!background(!a->medal && crashes>=6?"CONGRATT":medal[a->medal]))
        background("CONGRATF");
    for(int i=0;i<3;i++){
        rect(podium[i]-9,394,48,22,NAVY);
        result_clock(medal_target(a,a->difficulty,group,i),podium[i],405,11*(i+1));
    }
    result_clock(a->info[8]/1000,130,196,0);
    if(!a->success)ribbon("TIME UP",320,136,65,1);
    int start=0;
    if(a->medal==1){
        if(!a->tick)live_variant(22,0);
        start=1718;
    }
    for(int i=0;i<a->stars && start<=ms;i++,start+=350){
        if(prev<start)live_variant(4,0);
        sprite("TIMES",0,235+65*i,188);
    }
    int shown=0,whole=tricks<50?tricks/10:5;
    for(int i=0;i<whole && start<=ms;i++,start+=250){
        if(prev<start)live_variant(2,0);
        sprite("TRICKE",(ms-start)/50%12,220+75*i,268);
        shown+=10;
    }
    if(whole<5){
        int n=0;
        for(int i=0;i<tricks%10 && start<=ms;i++,start+=100){
            if(prev<start)live_variant(4,2);
            n++;
        }
        if(n)sprite("TRICKS",n-1,235+75*whole,268);
        shown+=n;
    }else if(ms>=start)shown=tricks;
    result_number(shown,285);
    int count=0;
    for(int i=0;i<crashes && start<=ms;i++){
        int variant=i<5?i:0;
        if(prev<start)live_variant(18,variant);
        sprite("CRASHS",i/5%2,235+i%5*65+(i>=5?3:0),332+i/5*5);
        count++;
        start+=crash_ms[variant];
    }
    result_number(count,355);
    if(count==crashes && celebration(ms-start,tricks)){
        draw_fireworks();
        return;
    }
    if(a->award){
        char line[32];
        snprintf(line,sizeof line,"CAR %02d UNLOCKED",a->award);
        ribbon(line,320,135,113,1);
    }
    sprite("CON_GO",0,585,426);
    label(PROMPT_NEXT,559,375,1);
}

static void victory(const App *a)
{
    background("CONGRATG");
    sprite("FWORKS", a->tick % 24, 336, 243);
    text_at("GRAND PRIX", 335, 201, 3, WHITE);
    text_at("CHAMPION", 335, 257, 4, GOLD);
    sprite("CON_GO", 0, 585, 426);
    label(PROMPT_NEXT, 559, 375, 1);
}

void draw_menu(const App *a)
{
    switch (a->page) {
    case TITLE: title(a); break;
    case TRACKS: tracks(a); break;
    case PRIX: prix(a); break;
    case CARS: cars(a); break;
    case SLOTS: slots(a); break;
    case PAUSED: pause_menu(a); break;
    case RESULT: result(a); break;
    case VICTORY: victory(a); break;
    case CREDITS:
        background("CREDITS");
        port_credit();
        label(PROMPT_BACK, 320, 449, 1);
        break;
    default: return;
    }
    if (a->save_error)
        label("SAVE FAILED", 320, 18, 1);
}
