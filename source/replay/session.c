/* Scripted host for integration tests. No production scene records are replaced. */
#include "../loop.h"
#include "../scenes/scenes.h"
#include "../dispatch/dispatch.h"
#include "../persistence/persistence.h"
#include "../platform/platform.h"
#include "../stream/stream.h"
#include <string.h>

typedef int (*Replay)(unsigned);
typedef struct {
    unsigned track, stage, launches, writes, draws, tick, error;
    SceneState state;
    SceneLoader loader;
    DispatchMenu menu;
    Times table;
    Placements places;
    const char *dir;
    Replay play;
    SoundStream music;
    SoundDevice device;
} Session;
static Session session;
static uint32_t now(void) { return ++session.tick; }
static int empty_queue(PlatformMessage *m) { (void)m; return 0; }
static void idle(void) {}
static void begin(unsigned n) { session.tick=n; }
static void input(GameLoop *g) { g->input.primary=1; }
static void present(void) { ++session.draws; }
static uintptr_t menu_event(void *user,MenuCommand cmd,uintptr_t a,uintptr_t b,uintptr_t c,uintptr_t d) {
    (void)a; (void)b; (void)c; (void)d;
    Session *p=user;
    if (cmd==MENU_FINISH_MENU && !p->state.active) {
        if (p->stage==0) {
            p->stage=1;
            activate_scene(&p->state,(int)p->track-1);
        } else if (p->stage==1) {
            p->stage=2;
            activate_scene(&p->state,7);
        }
    }
    return 0;
}
static uintptr_t service(void *user,SceneCommand cmd,uintptr_t a,uintptr_t b,uintptr_t c) {
    Session *p=user;
    SceneState *s=&p->state;
    switch(cmd) {
    case SCENE_RACE: {
        ++p->launches;
        int seconds=p->play((unsigned)a);
        if (seconds<0 || a!=p->track) p->error=1;
        s->seconds=(unsigned)seconds;
        s->success=seconds>=0;
        break;
    }
    case SCENE_RANK:
        times_insert(&p->table,(unsigned)a,(int32_t)b,&p->places);
        times_pack(&p->table,s->times);
        break;
    case SCENE_OPEN:
        return !strcmp((const char *)a,"saves\\times.dat") && !strcmp((const char *)b,"wb");
    case SCENE_WRITE:
        if (b!=480 || c!=1 || memcmp((void *)a,s->times,480) || !save_times(p->dir,&p->table))
            p->error=1;
        else ++p->writes;
        break;
    case SCENE_TICKS:return now();
    case SCENE_ENTER:enter_scene(s,&p->loader);break;
    case SCENE_DISPATCH:
        p->menu.active=s->active;
        dispatch_frame(&p->menu);
        break;
    case SCENE_PRESENT:present();break;
    default:break;
    }
    return 0;
}
static void dispatch(GameLoop *g) {
    dispatch_frame(&session.menu);
    if (session.stage==2 || ++session.tick>1000) g->input.exit_requested=1;
}
void replay_audio(int16_t *dest, size_t frames) { sound_render(&session.device,dest,frames); }
int replay_session(unsigned track,const char *dir,Replay play,const uint8_t *music,size_t size) {
    if (track<1 || track>7) return 0;
    Session *p=&session;
    memset(p,0,sizeof *p);
    p->track=track; p->dir=dir; p->play=play;
    if (!stream_load(&p->music,music,size) || !sound_init(&p->device,44100,NULL,0,&p->music)) return 0;
    if (!load_times(dir,&p->table)) return 0;
    SceneItem items[8]={0};
    items[track-1].command=2;
    items[track-1].sprites=1;
    items[7].command=100;
    items[7].target=1;
    ScenePage pages[2]={{.items=items},{.items=items}};
    MenuScene scenes[2]={{0},{0}};
    p->state=(SceneState){.user=p,.call=service,.pages=pages};
    p->menu=(DispatchMenu){.scenes=scenes,.call=menu_event,.user=p};
    Platform platform={0};
    PlatformHost host={.ticks=now,.peek=empty_queue};
    platform_bind(&platform,&host);
    GameLoop game={0};
    LoopServices services={.ticks=platform_ticks,.pump=platform_pump,.begin=begin,.input=input,
        .audio_state=idle,.audio_service=idle,.dispatch=dispatch,.present=present,.black_palette=idle};
    game_loop(&game,&services);
    platform_bind(NULL,NULL);
    Times reload={0};
    return !p->error && p->stage==2 && p->launches==1 && p->writes==1 &&
        p->draws>=4 && p->state.active==1 && load_times(dir,&reload) &&
        !memcmp(&reload,&p->table,sizeof reload);
}
