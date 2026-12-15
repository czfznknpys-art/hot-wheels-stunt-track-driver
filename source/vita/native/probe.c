/* Single-course bring-up harness, excluded from the library. */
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

static int controls(unsigned buttons) {
    int keys=0;
    if(buttons&SCE_CTRL_LEFT)keys|=LEFT;
    if(buttons&SCE_CTRL_RIGHT)keys|=RIGHT;
    if(buttons&(SCE_CTRL_UP|SCE_CTRL_CROSS))keys|=GAS;
    if(buttons&(SCE_CTRL_DOWN|SCE_CTRL_SQUARE))keys|=BRAKE;
    if(buttons&SCE_CTRL_LTRIGGER)keys|=ROLL_LEFT;
    if(buttons&SCE_CTRL_RTRIGGER)keys|=ROLL_RIGHT;
    return keys;
}
static void missing(uint32_t *screen) {
    /* 5x7 diagnostic glyphs, no font asset required. */
    const char chars[]=" NEDUX0:AT/S";
    const unsigned char bits[][7]={
        {0},{17,25,25,21,19,19,17},{31,16,16,30,16,16,31},{30,17,17,17,17,17,30},
        {17,17,17,17,17,17,14},{17,17,10,4,10,17,17},{14,17,19,21,25,17,14},
        {0,4,4,0,4,4,0},{14,17,17,31,17,17,17},{31,4,4,4,4,4,4},
        {1,2,2,4,8,8,16},{15,16,16,14,1,1,30}};
    const char msg[]="NEED UX0:DATA/STUNT";
    for(unsigned i=0;i<sizeof msg-1;i++){
        const unsigned char *rows=bits[strchr(chars,msg[i])-chars];
        for(int y=0;y<56;y++)for(int x=0;x<40;x++)
            if(rows[y/8]&(16>>(x/8)))screen[(244+y)*960+24+i*48+x]=0xffffffff;
    }
}
int main(void) {
    SceUID id=sceKernelAllocMemBlock("STUNT scanout",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,2*PAGE,NULL);
    void *base=NULL;
    if(id<0 || sceKernelGetMemBlockBase(id,&base)<0)return 1;
    memset(base,0,2*PAGE);
    SceDisplayFrameBuf fb={sizeof fb,base,960,SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,960,544};
    if(!race_begin("ux0:data/STUNT",1,1)){
        missing(base);
        sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME);
        sceDisplayWaitVblankStartMulti(360);
        return 2;
    }
    int port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,FRAMES,48000,SCE_AUDIO_OUT_MODE_STEREO);
    int status[15],result=1;
    for(unsigned tick=0;result>0;tick++){
        SceCtrlData pad={0};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<0){result=-1;break;}
        if(pad.buttons&SCE_CTRL_SELECT)break;
        result=race_advance(controls(pad.buttons),33+(tick%3==2));
        if(result<0)break;
        unsigned page=tick&1;
        fb.base=(unsigned char *)base+page*PAGE;
        race_frame(fb.base,status);
        if(sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME)<0){result=-1;break;}
        if(port>=0){
            race_audio(pcm[page]);
            race_audio(pcm[page]+2*HALF);
            if(sceAudioOutOutput(port,pcm[page])<0){result=-1;break;}
            sceDisplayWaitSetFrameBuf();
        }else sceDisplayWaitVblankStartMulti(2);
    }
    if(port>=0){sceAudioOutOutput(port,NULL);sceAudioOutReleasePort(port);}
    race_close();
    /* The active scanout stays valid until process teardown. */
    return result<0?3:0;
}
