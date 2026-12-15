#include "app.h"
#include "race_display.h"
extern uint32_t race_pixels[480*272];
#include "bridge.h"
#include <psp2/audioout.h>
#include <psp2/power.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/sysmem.h>
#ifdef RACE_PROFILE
#include <psp2/kernel/processmgr.h>
static unsigned stamp,sim_us,draw_tick_us,mix_us,queue_us,submit_us,display_us;
#define BEGIN_PHASE() (stamp=sceKernelGetProcessTimeLow())
#define END_PHASE(total) do { unsigned now=sceKernelGetProcessTimeLow(); \
    total+=now-stamp; stamp=now; } while(0)
#else
#define BEGIN_PHASE() ((void)0)
#define END_PHASE(total) ((void)0)
#endif
#include <string.h>
#include <psp2/kernel/threadmgr.h>

unsigned int _newlib_heap_size_user=128*1024*1024;
const unsigned int sceUserMainThreadStackSize=4*1024*1024;
enum { HALF=800, FRAMES=2*HALF, PAGE=2*1024*1024,
       SMALL_PAGE=768*1024, DISPLAY_BYTES=2*(PAGE+SMALL_PAGE) };
_Static_assert(512*272*4<=SMALL_PAGE && 960*544*4<=PAGE,"display page sizes");
/* Only the producer touches game state. Keep one extra slot for the
   last accepted buffer, which may still be playing on the device. */
enum { CHUNK=512, LOAD_EXTRA=8, PCM_SLOTS=5+LOAD_EXTRA };
static int extended_queue;
#ifdef RACE_PROFILE
#include <stdatomic.h>
static unsigned phase,slot_phase[PCM_SLOTS];
static atomic_uint max_gap[7],late[7],errors,settings_epoch;
static unsigned countdown_frames,countdown_slow;
#endif
_Static_assert(CHUNK%SCE_AUDIO_MIN_LEN==0,"audio block size");
static int16_t pcm[PCM_SLOTS][CHUNK*2];
static int port;
static SceUID ready=-1,space=-1,worker=-1;
static unsigned write_slot,used;
static int lengths[PCM_SLOTS];

static int playback(SceSize size,void *args){
    (void)size;
    (void)args;
    unsigned slot=0;
#ifdef RACE_PROFILE
    unsigned previous_output=0,seen_epoch=0;
#endif
    for(;;){
        sceKernelWaitSema(ready,1,NULL);
        if(!lengths[slot])break;
        int rc=sceAudioOutOutput(port,pcm[slot]);
#ifdef RACE_PROFILE
        unsigned now=sceKernelGetProcessTimeLow();
        unsigned stage=slot_phase[slot];
        if(rc<0)errors++;
        unsigned epoch=atomic_load(&settings_epoch);
        if(epoch!=seen_epoch){previous_output=0;seen_epoch=epoch;}
        if(stage && previous_output){
            unsigned gap=now-previous_output;
            if(gap>max_gap[stage])max_gap[stage]=gap;
            if(gap>16000)late[stage]++;
        }
        previous_output=now;
#else
        (void)rc;
#endif
        slot=(slot+1)%PCM_SLOTS;
        sceKernelSignalSema(space,1);
    }
    sceAudioOutOutput(port,NULL);
    return 0;
}

static void start_audio(void){
    port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,CHUNK,48000,SCE_AUDIO_OUT_MODE_STEREO);
    if(port<0)return;
    ready=sceKernelCreateSema("pcm ready",0,0,PCM_SLOTS,NULL);
    space=sceKernelCreateSema("pcm space",0,PCM_SLOTS-1-LOAD_EXTRA,PCM_SLOTS-1,NULL);
    if(ready<0 || space<0)return;
    worker=sceKernelCreateThread("STUNT audio",playback,0x10000100,0x10000,0,0,NULL);
    if(worker>=0 && sceKernelStartThread(worker,0,NULL)<0){
        sceKernelDeleteThread(worker);
        worker=-1;
    }
}

static void queue_audio(const int16_t *src,unsigned frames){
    if(worker<0)return;
    while(frames){
        if(!used)sceKernelWaitSema(space,1,NULL);
        unsigned n=CHUNK-used;
        if(n>frames)n=frames;
        memcpy(pcm[write_slot]+2*used,src,n*2*sizeof *src);
        used+=n;
        frames-=n;
        src+=2*n;
        if(used==CHUNK){
#ifdef RACE_PROFILE
            slot_phase[write_slot]=phase;
#endif
            lengths[write_slot]=CHUNK;
            write_slot=(write_slot+1)%PCM_SLOTS;
            used=0;
            sceKernelSignalSema(ready,1);
        }
    }
}

/* During synchronous track reads the main thread relinquishes the
   mixer and queue producer until this thread has fully joined. */
static SceUID load_thread=-1,load_done=-1;
#ifdef RACE_PROFILE
static unsigned load_blocks,load_gap_us,load_start,load_elapsed;
#endif
static int loading_audio(SceSize size,void *args){
    (void)size;
    (void)args;
    int16_t block[HALF*2];
#ifdef RACE_PROFILE
    unsigned previous=load_start;
#endif
    while(sceKernelPollSema(load_done,1)<0){
#ifdef RACE_PROFILE
        unsigned now=sceKernelGetProcessTimeLow();
        if(now-previous>load_gap_us)load_gap_us=now-previous;
        previous=now;
        load_blocks++;
#endif
        race_audio(block);
        queue_audio(block,HALF);
    }
    /* Fade over 100 ms, then finish any partially filled output block. */
    for(int part=0;part<6;part++){
        race_audio(block);
        for(int i=0;i<HALF*2;i++)
            block[i]=(int32_t)block[i]*(6*HALF-1-part*HALF-i/2)/(6*HALF);
        queue_audio(block,HALF);
    }
    if(used){
        memset(block,0,sizeof block);
        queue_audio(block,CHUNK-used);
    }
    return 0;
}

static void loading_music(int start){
    if(start){
        /* Reserve extra playback time only across storage and setup.
           Restore the four-block limit when the first track frame is ready. */
        extended_queue=sceKernelSignalSema(space,LOAD_EXTRA)>=0;
#ifdef RACE_PROFILE
        phase=1;
        errors=0;
        for(int i=1;i<=3;i++){max_gap[i]=0;late[i]=0;}
        countdown_frames=countdown_slow=0;
#endif
        /* Queue music before issuing the first storage request. */
        int16_t lead[HALF*2];
        for(int i=0;i<2;i++){
            race_audio(lead);
            queue_audio(lead,HALF);
        }
#ifdef RACE_PROFILE
        load_blocks=load_gap_us=load_elapsed=0;
        load_start=sceKernelGetProcessTimeLow();
#endif
        load_done=sceKernelCreateSema("STUNT loaded",0,0,1,NULL);
        if(load_done<0)return;
        load_thread=sceKernelCreateThread("STUNT loading music",loading_audio,0x10000100,0x10000,0,0,NULL);
        if(load_thread>=0 && sceKernelStartThread(load_thread,0,NULL)<0){
            sceKernelDeleteThread(load_thread);
            load_thread=-1;
        }
    }else{
#ifdef RACE_PROFILE
        load_elapsed=sceKernelGetProcessTimeLow()-load_start;
#endif
        if(load_thread>=0){
            sceKernelSignalSema(load_done,1);
            sceKernelWaitThreadEnd(load_thread,NULL,NULL);
            sceKernelDeleteThread(load_thread);
            load_thread=-1;
        }
#ifdef RACE_PROFILE
        phase=2;
#endif
        if(load_done>=0)sceKernelDeleteSema(load_done);
        load_done=-1;
    }
}

static void stop_audio(void){
    if(worker>=0){
        if(!used)sceKernelWaitSema(space,1,NULL);
        lengths[write_slot]=0;
        sceKernelSignalSema(ready,1);
        sceKernelWaitThreadEnd(worker,NULL,NULL);
        sceKernelDeleteThread(worker);
    }
    if(ready>=0)sceKernelDeleteSema(ready);
    if(space>=0)sceKernelDeleteSema(space);
    if(port>=0)sceAudioOutReleasePort(port);
}
static App app;
#include "settings.h"
#include "front_touch.h"
#include "rear_cursor.h"

static unsigned controls(const SceCtrlData *pad) {
    static const unsigned buttons[]={SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,
        SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_START,SCE_CTRL_SELECT,
        SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE};
    unsigned keys=0;
    for(unsigned i=0;i<sizeof buttons/sizeof *buttons;i++)
        if(pad->buttons&buttons[i])keys|=1u<<i;
    if(app.page==DRIVING && !editing)keys=driving_keys(keys)|(keys&UI_SELECT);
    /* Keep a menu direction latched until the stick crosses the inner
       dead zone. A diagonal movement must only select one item. */
    static unsigned stick;
    int x=(int)pad->lx-128, y=(int)pad->ly-128;
    if(app.page==DRIVING && !editing)y=0;
    int ax=x<0?-x:x, ay=y<0?-y:y;
    if(ax<40 && ay<40)stick=0;
    if((app.page==DRIVING && !editing) || !stick){
        if(ax>=ay && ax>64)stick=x<0?UI_LEFT:UI_RIGHT;
        else if(ay>64)stick=y<0?UI_UP:UI_DOWN;
        else if(app.page==DRIVING)stick=0;
    }
    if(!(keys&(UI_UP|UI_DOWN|UI_LEFT|UI_RIGHT)))keys|=stick;
    return keys;
}

int main(void) {
    SceUID id=sceKernelAllocMemBlock("STUNT scanout",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,DISPLAY_BYTES,NULL);
    void *base=NULL;
    if(id<0 || sceKernelGetMemBlockBase(id,&base)<0)return 1;
    memset(base,0,DISPLAY_BYTES);
    SceDisplayFrameBuf fb={sizeof fb,base,960,SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,960,544};
    if(!app_start(&app,"ux0:data/STUNT",1)){
        text_at("CHECK UX0:DATA/STUNT",320,205,4,0xffffffff);
        text_at("RUN PREPARE.PY WITH YOUR ORIGINAL DISC",320,256,2,0xff40eaff);
        for(int y=0;y<480;y++)memcpy((uint32_t*)base+960*(32+y)+160,canvas+640*y,640*4);
        sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME);
        sceDisplayWaitVblankStartMulti(360);
        return 2;
    }
    scePowerSetArmClockFrequency(444);
    front_init();
    cursor_init();
    load_settings();
    unsigned clear_pages=0,wait_release=0;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    start_audio();
    if(worker>=0)race_load_music(loading_music);
    unsigned previous=0;
    int16_t block[FRAMES*2];
    int result=0,scale_ok=1;
    unsigned samples=0,vblanks=0,slow=0,worst=0;
#ifdef RACE_PROFILE
    unsigned display_checks=0,display_mismatches=0,display_errors=0,settings_opens=0;
#endif
    unsigned editor_frames=0,editor_reused=0,ending_frames=0,ending_slow=0;
    for(unsigned tick=0;;tick++){
        unsigned begin=sceDisplayGetVcount();
        SceCtrlData pad={0};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<0){result=3;break;}
        unsigned held=controls(&pad),pressed=held&~previous;
        previous=held;
        unsigned shortcut=settings_shortcut(pressed,pad.buttons&SCE_CTRL_LTRIGGER,app.page);
        front_input(&held,&pressed);
        int pointer_dirty=rear_input(&held,&pressed);
        air_stick(pad.rx,pad.ry,&held);
        /* Consume launch-button and touchscreen carryover. Both input
           sources have latched their state, so a fresh tap skips normally. */
        if(tick==0 && app.page==INTRO)pressed=shortcut=0;
        unsigned page=tick&1;
        fb.base=(unsigned char *)base+page*PAGE;
        fb.width=fb.pitch=960;
        fb.height=544;
        race_small=0;
        if(!editing && !shortcut && app.page==TITLE && !trophy_shelf_open() &&
           app.choice==TITLE_SETTINGS && (pressed&(UI_OK|UI_SELECT)))shortcut=UI_L;
        if(!wait_release && (editing || shortcut)){
            if(shortcut)pressed=shortcut;
#ifdef RACE_PROFILE
            if(!editing && app.page==DRIVING)settings_opens++;
#endif
            settings_input(pressed);
#ifdef RACE_PROFILE
            if(!editing)settings_epoch++;
#endif
            if(editing){
                settings_draw(fb.base);
                draw_cursor(fb.base);
                sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME);
                sceDisplayWaitSetFrameBuf();
                continue;
            }
            clear_pages=3;
            wait_release=1;
        }
        if(wait_release){
            if(!(pad.buttons&(SCE_CTRL_SELECT|SCE_CTRL_START|SCE_CTRL_CROSS|SCE_CTRL_CIRCLE)))wait_release=0;
            held=pressed=0;
        }
        if(clear_pages&(1u<<page)){
            memset(fb.base,0,PAGE);
            clear_pages&=~(1u<<page);
        }
        /* The builder has no animation. Keep scanning the current page
           while the selection, pieces and notification are unchanged. */
        if(!pointer_dirty && !pressed && !clear_pages && editor_idle(&app)){
            app_mix(&app,block);
            queue_audio(block,FRAMES);
            unsigned spent=(unsigned)sceDisplayGetVcount()-begin;
            if(spent<2)sceDisplayWaitVblankStartMulti(2-spent);
            editor_reused++;
            tick--; /* no swap: keep the next write on the back page */
            continue;
        }
        int finishing=(app.page==OUTRO || app.page==RESULT) && !pressed;
        defer_finish=finishing;
        /* Pair two simulation ticks per scanout during active driving.
           Stop pairing immediately on pause, finish or a page change. */
        skip_present=app.page==DRIVING && !app.launching && !(pressed&UI_START);
#ifdef RACE_PROFILE
        int countdown=app.page==DRIVING && app.launching && !(pressed&UI_START);
#endif
        if(skip_present)BEGIN_PHASE();
        if(!app_tick(&app,held,pressed,fb.base))break;
        defer_finish=0;
        unsigned paired=skip_present && app.page==DRIVING && !app.launching;
        skip_present=0;
        if(paired){
            END_PHASE(sim_us);
            app_mix(&app,block);
            END_PHASE(mix_us);
            queue_audio(block,HALF);
            END_PHASE(queue_us);
            if(!app_tick(&app,held,0,fb.base))break;
            END_PHASE(draw_tick_us);
        }
        /* Preserve both 60 Hz audio blocks and effect updates, but
           present only the second tick during endings and results. */
#ifdef RACE_PROFILE
        if(app.page==EDITOR)phase=4;
        if(app.page==OUTRO)phase=5;
        if(app.page==RESULT)phase=6;
#endif
        if(finishing && (app.page==OUTRO || app.page==RESULT)){
            app_mix(&app,block);
            queue_audio(block,HALF);
            race_small=0;
            if(!app_tick(&app,held,0,fb.base))break;
#ifdef RACE_PROFILE
            if(app.page==RESULT)phase=6;
#endif
        }
        draw_cursor(fb.base);
        if(race_small){
            /* The 512-pitch pair never holds menus or SELECT settings.
               Keep the full-size pair for the 960-pitch fallback. */
            if(scale_ok)fb.base=(unsigned char *)base+2*PAGE+page*SMALL_PAGE;
            copy_race(fb.base,race_pixels,scale_ok);
            if(scale_ok){
                fb.width=480;
                fb.pitch=512;
                fb.height=272;
            }
        }
        int submitted=sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME);
        if(submitted<0 && race_small && scale_ok){
            scale_ok=0;
            fb.base=(unsigned char *)base+page*PAGE;
            copy_race(fb.base,race_pixels,0);
            fb.width=fb.pitch=960;
            fb.height=544;
            submitted=sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME);
        }
        if(submitted<0){result=4;break;}
        if(paired)END_PHASE(submit_us);
        if(extended_queue){
            sceKernelWaitSema(space,LOAD_EXTRA,NULL);
            extended_queue=0;
        }
        unsigned frames=app_samples(&app);
        app_mix(&app,block);
        if(paired)END_PHASE(mix_us);
        queue_audio(block,frames);
        if(paired)END_PHASE(queue_us);
#ifdef RACE_PROFILE
        phase=app.page==DRIVING && app.launching?3:0;
#endif
        sceDisplayWaitSetFrameBuf();
        if((paired || finishing || frames==FRAMES) && (unsigned)sceDisplayGetVcount()-begin<2)
            sceDisplayWaitVblankStart();
#ifdef RACE_PROFILE
        if(app.page==DRIVING){
            SceDisplayFrameBuf current={.size=sizeof current};
            display_checks++;
            if(sceDisplayGetFrameBuf(&current,SCE_DISPLAY_SETBUF_IMMEDIATE)<0)display_errors++;
            else if(current.base!=fb.base || current.width!=fb.width ||
                    current.height!=fb.height || current.pitch!=fb.pitch)display_mismatches++;
        }
        if(countdown){
            countdown_frames++;
            countdown_slow+=(unsigned)sceDisplayGetVcount()-begin>2;
        }
#endif
        if(app.page==EDITOR)editor_frames++;
        if(finishing){
            ending_frames++;
            ending_slow+=(unsigned)sceDisplayGetVcount()-begin>2;
        }
        if(paired){
            END_PHASE(display_us);
            unsigned duration=(unsigned)sceDisplayGetVcount()-begin;
            samples++;
            vblanks+=duration;
            slow+=duration>2;
            if(duration>worst)worst=duration;
        }else if((samples || editor_frames || ending_frames) &&
                 app.page!=DRIVING && app.page!=OUTRO && app.page!=RESULT && app.page!=EDITOR){
            /* Keep file I/O out of the race. */
            FILE *log=fopen("ux0:data/STUNT/RACEPERF.LOG","a");
            if(log){
                if(samples)fprintf(log,"course=%d wide=%d scaler=%d frames=%u vblanks=%u over_budget=%u worst_vblanks=%u\n",
                        app.course,vita_wide,scale_ok,samples,vblanks,slow,worst);
#ifdef RACE_PROFILE
                if(display_checks){
                    fprintf(log,"display-v5 checks=%u mismatches=%u errors=%u settings_opened=%u\n",
                        display_checks,display_mismatches,display_errors,settings_opens);
                    display_checks=display_mismatches=display_errors=settings_opens=0;
                }
                if(load_elapsed){
                    fprintf(log,"loading-v3 read_us=%u music_blocks=%u longest_producer_gap_us=%u\n",load_elapsed,load_blocks,load_gap_us);
                    fprintf(log,"output-v3 max_gap_us read=%u transition=%u countdown=%u gaps_over_16ms=%u,%u,%u errors=%u countdown_frames=%u slow=%u\n",
                        atomic_load(&max_gap[1]),atomic_load(&max_gap[2]),atomic_load(&max_gap[3]),
                        atomic_load(&late[1]),atomic_load(&late[2]),atomic_load(&late[3]),
                        atomic_load(&errors),countdown_frames,countdown_slow);
                    load_elapsed=0;
                }
                if(editor_frames || ending_frames){
                    fprintf(log,"end-v4 editor_draw=%u reused=%u finish_frames=%u over_budget=%u max_gap_us_editor_outro_result=%u,%u,%u gaps_over_16ms=%u,%u,%u\n",
                            editor_frames,editor_reused,ending_frames,ending_slow,
                            atomic_load(&max_gap[4]),atomic_load(&max_gap[5]),atomic_load(&max_gap[6]),
                            atomic_load(&late[4]),atomic_load(&late[5]),atomic_load(&late[6]));
                    for(int i=4;i<=6;i++){max_gap[i]=0;late[i]=0;}
                }
                if(samples)fprintf(log,"cached-v2 avg_us first_tick=%u second_tick_with_draw=%u mix=%u enqueue=%u copy_submit=%u wait=%u audio_worker=%d\n",
                        sim_us/samples,draw_tick_us/samples,mix_us/samples,queue_us/samples,submit_us/samples,display_us/samples,worker>=0);
#endif
                fclose(log);
            }
#ifdef RACE_PROFILE
            sim_us=draw_tick_us=mix_us=queue_us=submit_us=display_us=0;
#endif
            samples=vblanks=slow=worst=0;
            editor_frames=editor_reused=ending_frames=ending_slow=0;
        }
    }
    stop_audio();
    app_close();
    return result;
}
