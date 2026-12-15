#include "app.h"
#include "bridge.h"
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/sysmem.h>
#include <string.h>

unsigned int _newlib_heap_size_user=128*1024*1024;
const unsigned int sceUserMainThreadStackSize=4*1024*1024;
enum { HALF=800, FRAMES=2*HALF, PAGE=2*1024*1024 };
_Static_assert(FRAMES%SCE_AUDIO_MIN_LEN==0,"audio block size");
static int16_t pcm[2][FRAMES*2];
static App app;

static unsigned controls(const SceCtrlData *pad) {
    static const unsigned buttons[]={SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,
        SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_START,SCE_CTRL_SELECT,
        SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE};
    unsigned keys=0;
    for(unsigned i=0;i<sizeof buttons/sizeof *buttons;i++)
        if(pad->buttons&buttons[i])keys|=1u<<i;
    /* Keep a menu direction latched until the stick crosses the inner
       dead zone. A diagonal movement must only select one item. */
    static unsigned stick;
    int x=(int)pad->lx-128, y=(int)pad->ly-128;
    if(app.page==DRIVING)y=0;
    int ax=x<0?-x:x, ay=y<0?-y:y;
    if(ax<40 && ay<40)stick=0;
    if(app.page==DRIVING || !stick){
        if(ax>=ay && ax>64)stick=x<0?UI_LEFT:UI_RIGHT;
        else if(ay>64)stick=y<0?UI_UP:UI_DOWN;
        else if(app.page==DRIVING)stick=0;
    }
    if(!(keys&(UI_UP|UI_DOWN|UI_LEFT|UI_RIGHT)))keys|=stick;
    return keys;
}

int main(void) {
    SceUID id=sceKernelAllocMemBlock("STUNT scanout",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,2*PAGE,NULL);
    void *base=NULL;
    if(id<0 || sceKernelGetMemBlockBase(id,&base)<0)return 1;
    memset(base,0,2*PAGE);
    SceDisplayFrameBuf fb={sizeof fb,base,960,SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,960,544};
    if(!app_open(&app,"ux0:data/STUNT")){
        text_at("CHECK UX0:DATA/STUNT",320,205,4,0xffffffff);
        text_at("RUN PREPARE.PY WITH YOUR ORIGINAL DISC",320,256,2,0xff40eaff);
        for(int y=0;y<480;y++)memcpy((uint32_t*)base+960*(32+y)+160,canvas+640*y,640*4);
        sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME);
        sceDisplayWaitVblankStartMulti(360);
        return 2;
    }
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    int port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,FRAMES,48000,SCE_AUDIO_OUT_MODE_STEREO);
    unsigned previous=0,slot=0,used=0;
    int16_t block[FRAMES*2];
    int result=0;
    for(unsigned tick=0;;tick++){
        SceCtrlData pad={0};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<0){result=3;break;}
        unsigned held=controls(&pad),pressed=held&~previous;
        previous=held;
        unsigned page=tick&1;
        fb.base=(unsigned char *)base+page*PAGE;
        if(!app_tick(&app,held,pressed,fb.base))break;
        if(sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME)<0){result=4;break;}
        /* 800 samples per vblank is not divisible by the device's
           64-sample granularity. Queue pairs across page changes. */
        unsigned frames=app_samples(&app);
        app_mix(&app,block);
        for(unsigned i=0;i<frames;i+=HALF){
            memcpy(pcm[slot]+2*used,block+2*i,HALF*2*sizeof *block);
            used+=HALF;
            if(used==FRAMES){
                if(port>=0 && sceAudioOutOutput(port,pcm[slot])<0){
                    sceAudioOutReleasePort(port);
                    port=-1;
                }
                used=0;
                slot^=1;
            }
        }
        sceDisplayWaitSetFrameBuf();
        if(frames==FRAMES)sceDisplayWaitVblankStart();
    }
    if(port>=0){sceAudioOutOutput(port,NULL);sceAudioOutReleasePort(port);}
    app_close();
    return result;
}
