#if !defined(__vita__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "app.h"
#include "difficulty.h"
#include "../../tracks/tracks.h"
int next_difficulty;
#include "bridge.h"
#include "viewport.h"
#include "../../models/live.h"
#include "../../stream/live.h"
#include <stdio.h>
#include <time.h>
#include <string.h>
#include "trophies.h"
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS) || defined(__vita__) || defined(TEST_VITA_MENU)
int trophy_shelf_open(void){return shelf;}
#endif

#ifdef __vita__
#include <psp2/kernel/threadmgr/thread.h>
#endif

/* GetTickCount is a wrapping millisecond counter, independent of wall time. */
static uint32_t startup_ms(void) {
#ifdef __vita__
    return (uint32_t)(sceKernelGetSystemTimeWide()/1000);
#elif defined(CLOCK_MONOTONIC)
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)==0)
        return (uint32_t)t.tv_sec*1000u+(uint32_t)(t.tv_nsec/1000000);
    return 1;
#else
    struct timespec t;
    if(timespec_get(&t,TIME_UTC)!=TIME_UTC)return 1;
    return (uint32_t)t.tv_sec*1000u+(uint32_t)(t.tv_nsec/1000000);
#endif
}

const char *root_path;
uint32_t canvas[640*480];
#ifdef __vita__
uint32_t race_pixels[480*272] __attribute__((aligned(64)));
#endif
static int playing_movie,preview;
int defer_finish;
static unsigned message_ticks;
int editor_idle(const App *a){
    return a->page==EDITOR && a->tick && !message_ticks && !editor_changed();
}
static const char *message;

static void warn(const char *s) {
    message=s;
    message_ticks=90;
}

static void enter(App *a,enum Page page,int choice) {
    a->page=page;
    a->choice=choice;
    a->tick=0;
}

static void soundtrack(void) {
    if(!music_begin("MENU"))warn("MENU AUDIO ERROR");
}

static void title(App *a) {
    film_end();
    playing_movie=0;
    race_close();
    preview=0;
    soundtrack();
#if defined(__vita__) || defined(TEST_VITA_MENU)
    enter(a,TITLE,title_order[0]);
#else
    enter(a,TITLE,0);
#endif
}

static int touch;

int touch_layout(void) { return touch; }

/* Audio sample frames per presentation at 48 kHz. Keep the original
   launch, film and menu clocks independent of race presentation. */
unsigned app_samples(const App *a) {
    return ((a->page==DRIVING && !a->launching) || a->page==OUTRO ||
            a->page==RESULT) ? 800u : 1600u;
}

void app_mix(const App *a,int16_t stereo[3200]) {
    if(a->page==PAUSED) memset(stereo,0,2*app_samples(a)*sizeof *stereo);
    else {
        race_audio(stereo);
        if(app_samples(a)==1600)race_audio(stereo+1600);
    }
}

int app_open(App *a,const char *root) {
    return app_start(a,root,0);
}

int app_start(App *a,const char *root,int touch_input) {
    touch=touch_input;
    memset(a,0,sizeof *a);
    /* 00425c3e / 00425d44 and 0042771a seed from GetTickCount during
     * startup. Audio bank changes and later shows retain the same stream. */
    game_random_seed=startup_ms();
    live_random_state(&game_random_seed);
    message_ticks=preview=0;
    root_path=root;
    a->stage=a->course=1;
    if(!profile_load(a) || !art_init())return 0;
    load_book(a);
    playing_movie=film_begin("INTRO");
    if(playing_movie)enter(a,INTRO,0);
    else title(a);
    return 1;
}

void app_close(void) {
    film_end();
    race_close();
    art_close();
    release_menu_audio();
}

static void select_car(App *a) {
    for(int i=0;i<12;i++)
        if(a->wheel[i].enabled && a->wheel[i].model==(unsigned)a->car){
            enter(a,CARS,i);
            return;
        }
}

static void start_race(App *a) {
    preview=0;
    int ok=a->mode==CUSTOM ? race_custom(root_path,a->car,a->pieces) :
           race_begin(root_path,a->course,a->car);
    if(!ok){
        title(a);
        warn("COURSE LOAD FAILED");
        return;
    }
    a->difficulty=a->mode==CUSTOM?LEVEL_HARD:next_difficulty;
    if(a->mode==GRAND_PRIX && a->difficulty!=LEVEL_HARD){
        TrackConfig track={0};
        if(track_config(&track,a->course,"data"))
            race_deadline(1000*level_seconds(track.target_ms/1000,a->difficulty));
    }
    race_timed(a->mode==GRAND_PRIX);
    a->launching=a->mode!=CUSTOM;
    a->launch_tick=-1;
    a->gear=0;
    a->race_tick=0;
    a->award=0;
    a->success=0;
    enter(a,DRIVING,0);
}

static void show_result(App *a) {
    race_close();
    soundtrack();
    if(a->award)menu_sound(5);
    enter(a,RESULT,0);
}

static void finish(App *a) {
    int stats[5]={0};
    race_stats(stats);
    a->success=a->mode!=GRAND_PRIX || race_won();
    if(!profile_finish(a,stats[0],stats[1],stats[2],stats[3],stats[4]))
        warn("SAVE FAILED");
    else store_book(record_race(book,a));
    if(a->success && a->mode!=CUSTOM){
        a->outro_frames=0;
        a->outro_due_ms=game_outro_delay();
        enter(a,OUTRO,0);
    }
    else show_result(a);
}

static void navigate(App *a,unsigned pressed) {
    int dir=(pressed&(UI_LEFT|UI_UP|UI_L))?-1:(pressed&(UI_RIGHT|UI_DOWN|UI_R))?1:0;
    int ok=pressed&(UI_OK|UI_START),back=pressed&UI_BACK;
    if(pressed && a->page!=PAUSED && a->page!=INTRO && !playing_movie)menu_sound(4);
    switch(a->page){
    case INTRO: if(ok || back)title(a);break;
    case TITLE:
#if defined(__vita__) || defined(TEST_VITA_MENU)
        a->choice=title_move(a->choice,dir,pressed);
#else
        a->choice=(a->choice+dir+TITLE_COUNT)%TITLE_COUNT;
#endif
        if(ok)switch(a->choice){
        case 0:a->mode=PRACTICE;a->course=1;enter(a,TRACKS,0);break;
        case 1:
            a->mode=GRAND_PRIX;
            memset(a->seconds,0,sizeof a->seconds);
            a->stage=a->course=1;
            enter(a,PRIX,0);
            break;
        case 2:a->mode=CUSTOM;a->course=0;enter(a,SLOTS,a->slot);break;
        case 3:enter(a,CREDITS,0);break;
        case 4:enter(a,QUIT,0);break;
        }
        break;
    case CREDITS:if(ok || back)enter(a,TITLE,3);break;
    case PRIX:
        if(back)enter(a,TITLE,1);
        else if(ok)select_car(a);
        break;
    case TRACKS:
        if(back){enter(a,TITLE,0);break;}
        if(dir){
            for(int i=0;i<6;i++){
                a->choice=(a->choice+6+dir)%6;
                if(a->available[a->choice])break;
            }
            a->course=a->choice+1;
        }
        /* Secondary action on the original hidden Wire selection. */
        if((pressed&UI_TRIANGLE) && a->available[5]){
            a->course=7;
            select_car(a);
        }else if(ok && a->available[a->choice])select_car(a);
        break;
    case SLOTS:
        if(back){enter(a,TITLE,2);break;}
        if(pressed&(UI_UP|UI_DOWN))a->choice^=2;
        else if(dir)a->choice^=1;
        a->slot=a->choice;
        if(ok){
            if(editor_open(a))enter(a,EDITOR,0);
            else warn("CHECK GARAGE DATA");
        }
        break;
    case EDITOR:{
        int action=editor_input(a,pressed);
        if(action>0)select_car(a);
        if(action<0)enter(a,SLOTS,a->slot);
        break;
    }
    case CARS:
        if(back){
            if(a->mode==CUSTOM)enter(a,EDITOR,0);
            else if(a->mode==GRAND_PRIX)enter(a,PRIX,0);
            else enter(a,TRACKS,a->course==7?0:a->course-1);
            if(a->course==7)a->course=1;
            break;
        }
        if(dir){
            for(int i=0;i<12;i++){
                a->choice=(a->choice+12+dir)%12;
                if(a->wheel[a->choice].enabled)break;
            }
            a->car=a->wheel[a->choice].model;
        }
        if(ok)start_race(a);
        break;
    case PAUSED:
        a->choice=(a->choice+dir+3)%3;
        if(back || pressed&UI_START || (ok && !a->choice))enter(a,DRIVING,0);
        else if(ok && a->choice==1)start_race(a);
        else if(ok)title(a);
        break;
    case OUTRO:if(ok || back)show_result(a);break;
    case RESULT:
        if((ok || back) && skip_fireworks())break;
        if(!ok && !back)break;
        if(a->mode!=GRAND_PRIX)title(a);
        else if(a->success && a->stage==6){
            playing_movie=film_begin("WIN");
            enter(a,VICTORY,0);
        }else{
            a->stage=a->success?a->stage+1:1;
            a->course=a->stage;
            enter(a,PRIX,0);
        }
        break;
    case VICTORY:
        if(ok || back){
            if(playing_movie){film_end();playing_movie=0;soundtrack();}
            else title(a);
        }
        break;
    default:break;
    }
}

static void paint(uint32_t *out,int hud) {
    if(race_small && hud){
        for(int y=hud==1?234:0;y<272;y++){
            const uint32_t *src=canvas+(y*30/17)*640;
            for(int x=0;x<480;x++){
                uint32_t color=src[x*4/3];
                if(color)out[y*480+x]=color;
            }
        }
        return;
    }
    for(int y=hud==1?(WIDE?468:465):0;y<(WIDE?544:540);y++){
        uint32_t *row=out+(y+(WIDE?0:2))*960+(WIDE?0:120);
        const uint32_t *src=canvas+(WIDE?y*15/17:y*8/9)*640;
        if(WIDE && !hud){
            for(int x=0;x<320;x++){
                row[3*x]=row[3*x+1]=src[2*x];
                row[3*x+2]=src[2*x+1];
            }
            continue;
        }
        for(int x=0;x<(WIDE?960:720);x++){
            uint32_t color=src[WIDE?x*2/3:x*8/9];
            if(!hud || color)row[x]=color;
        }
    }
}

static void hud(const App *a,uint32_t *screen) {
    int logo,bar;
    game_instruments(&logo,&bar);
    int t=(a->mode==GRAND_PRIX?a->info[13]-a->info[8]:a->info[8])/1000;
    t=t<0?0:t>599?599:t;
    memset(canvas+410*640,0,sizeof(uint32_t)*640*70);
    instrument(logo,99,450);
    instrument(17,317,450);
    instrument(18,534,450);
    instrument(t/60,521,448);
    instrument(t/10%6,559,448);
    instrument(t%10,591,448);
    instrument(bar,317,461);
    paint(screen,1);
}

int app_tick(App *a,unsigned held,unsigned pressed,uint32_t *screen) {
#if defined(__vita__) || defined(TEST_VITA_MENU)
    if(a->page==TITLE && !shelf && a->choice==TITLE_TROPHIES &&
       (pressed&(UI_OK|UI_START)))pressed=UI_SQUARE;
#endif
    if(a->page==TITLE && (shelf || (pressed&UI_SQUARE))){
        if(pressed&UI_SQUARE)shelf=!shelf;
        if(pressed&UI_BACK)shelf=0;
        pressed=0;
    }
    if(a->page==DRIVING && (pressed&UI_START))enter(a,PAUSED,0);
    else if(a->page!=DRIVING && pressed)navigate(a,pressed);
    if(a->page==QUIT)return 0;
    if(a->page==DRIVING){
        int mask=0;
        if(held&UI_LEFT)mask|=LEFT;
        if(held&UI_RIGHT)mask|=RIGHT;
        if(held&(UI_UP|UI_OK))mask|=GAS;
        if(held&(UI_DOWN|UI_SQUARE))mask|=BRAKE;
        if(held&UI_L)mask|=ROLL_LEFT;
        if(held&UI_R)mask|=ROLL_RIGHT;
        if(a->launching){
            if(a->launch_tick<0){
                int r=game_intro_step();
                if(r<0){title(a);warn("COURSE READ FAILED");return 1;}
                if(!r)a->launch_tick=0;
            }
#if defined(__vita__) || defined(RACE_CHECK)
            race_small=WIDE;
#endif
#ifdef __vita__
            if(race_small)screen=race_pixels;
#endif
            race_draw(screen,a->info,a->launch_tick);
            if(a->launch_tick>=0){
                int phase=(a->launch_tick-56)/15+1;
                if(a->launch_tick<56)phase=1;
                if(phase==5 && (mask&GAS))a->gear=-1;
                if(phase>=6){
                    if(!a->gear && (mask&GAS))a->gear=1;
                    game_launch(a->gear);
                    a->launching=0;
                    menu_sound(21);
                }else if(phase>=3 && (a->launch_tick-56)%15==0)menu_sound(20);
                int light=phase<3?21:19+phase;
                memset(canvas,0,sizeof canvas);
                sprite("HUDMENU",light,109,222);
                sprite("HUDMENU",light,529,222);
                paint(screen,2);
                a->launch_tick++;
            }
            return 1;
        }
        int running=race_advance(mask,16+(a->race_tick%3!=0));
        a->race_tick++;
        if(running<0){title(a);warn("COURSE READ FAILED");}
        else{
            if(running && skip_present){
                race_frame(NULL,a->info);
                a->tick++;
                return 1;
            }
#if defined(__vita__) || defined(RACE_CHECK)
            race_small=WIDE && running;
#endif
#ifdef __vita__
            if(race_small)screen=race_pixels;
#endif
            race_frame(screen,a->info);
            if(a->mode!=CUSTOM && a->race_tick<60){
                int frame=a->race_tick<30?25:26;
                memset(canvas,0,sizeof canvas);
                sprite("HUDMENU",frame,109,222);
                sprite("HUDMENU",frame,529,222);
                paint(screen,2);
            }
            if(running){
                hud(a,screen);
                a->tick++;
                return 1;
            }
            finish(a);
        }
    }
    if(a->page==OUTRO){
        /* Deadlines run on the original millisecond clock. At 60 Hz each
           26 ms impact frame gets at least one presentation. */
        uint32_t *target=screen;
#if defined(__vita__) || defined(RACE_CHECK)
        race_small=WIDE;
#endif
#ifdef __vita__
        if(race_small)target=race_pixels;
#endif
        int status=1,drawn=0;
        while(a->outro_due_ms<=a->tick*1000/60){
            status=outro_step(defer_finish?NULL:target);
            if(status<=0)break;
            drawn=1;
            a->outro_frames++;
            int delay=game_outro_delay();
            a->outro_due_ms+=delay;
            if(!delay)break;
        }
        if(status>0){
            if(!drawn && !defer_finish)present_frame(target);
            a->tick++;
            return 1;
        }
#if defined(__vita__) || defined(RACE_CHECK)
        race_small=0;
#endif
        show_result(a);
        if(status<0)warn("OUTRO READ FAILED");
    }
    int full_movie=WIDE;
#if defined(__vita__) || defined(TEST_VITA_MENU)
    if(a->page==INTRO)full_movie=1;
#endif
    if(playing_movie && full_movie && !message_ticks){
        if(film_draw(a->tick,screen)){a->tick++;return 1;}
        if(a->page==INTRO)title(a);
        else {film_end();playing_movie=0;soundtrack();}
    }else if(playing_movie && !film_tick(a->tick)){
        if(a->page==INTRO)title(a);
        else {film_end();playing_movie=0;soundtrack();}
    }
    if(!playing_movie){
        if(a->page==EDITOR)editor_draw(a);
        else draw_menu(a);
        show_book(a);
        if(a->page==CARS){
            if(preview!=a->car)preview=preview_load(root_path,a->car)?a->car:0;
            if(preview)car_draw((uint8_t*)canvas,640,480,157,222,45,0,
                                (1370+a->tick*12)%4096,264);
        }
    }
    if(message_ticks){
        text_at(message,320,32,2,0xff40eaff);
        --message_ticks;
    }
    if(!defer_finish || a->page!=RESULT)paint(screen,0);
    a->tick++;
    return 1;
}
