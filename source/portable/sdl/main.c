/* SDL2 adapter for the same app and stereo mixer as vita/native/main.c. */
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "../engine/app.h"
#include "../engine/bridge.h"

enum { WIDTH=720, HEIGHT=540, STRIDE=960, SAMPLES=1600, RATE=48000 };
static App game;
static uint32_t frame[STRIDE*544];
static int16_t audio[2*SAMPLES];
static Uint8 down[SDL_NUM_SCANCODES];

static const struct Binding {
    SDL_Scancode key;
    unsigned action;
} bindings[]={
    {SDL_SCANCODE_UP,UI_UP}, {SDL_SCANCODE_W,UI_UP},
    {SDL_SCANCODE_DOWN,UI_DOWN}, {SDL_SCANCODE_S,UI_DOWN},
    {SDL_SCANCODE_LEFT,UI_LEFT}, {SDL_SCANCODE_A,UI_LEFT},
    {SDL_SCANCODE_RIGHT,UI_RIGHT}, {SDL_SCANCODE_D,UI_RIGHT},
    {SDL_SCANCODE_Z,UI_L}, {SDL_SCANCODE_Q,UI_L},
    {SDL_SCANCODE_X,UI_R}, {SDL_SCANCODE_E,UI_R},
    {SDL_SCANCODE_RETURN,UI_OK}, {SDL_SCANCODE_KP_ENTER,UI_OK},
    {SDL_SCANCODE_ESCAPE,UI_BACK},
    {SDL_SCANCODE_P,UI_START}, {SDL_SCANCODE_SPACE,UI_START},
    {SDL_SCANCODE_BACKSPACE,UI_SQUARE}, {SDL_SCANCODE_DELETE,UI_SQUARE},
    {SDL_SCANCODE_T,UI_TRIANGLE}
};

static unsigned actions(void) {
    unsigned mask=0;
    for (size_t i=0;i<sizeof bindings/sizeof bindings[0];++i)
        if (down[bindings[i].key]) mask|=bindings[i].action;
    return mask;
}

#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
#include "mouse.h"
#endif

static int poll(unsigned *held,unsigned *pressed) {
    SDL_Event ev;
    *pressed=0;
    while (SDL_PollEvent(&ev)) {
        if (ev.type==SDL_QUIT) return 0;
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
        *pressed|=desktop_event(&game,&ev);
#endif
        if (ev.type==SDL_WINDOWEVENT && ev.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
            memset(down,0,sizeof down);
            *pressed=0;
        }
        if ((ev.type==SDL_KEYDOWN || ev.type==SDL_KEYUP) && !ev.key.repeat) {
            unsigned code=ev.key.keysym.scancode;
            if (code>=SDL_NUM_SCANCODES) continue;
            unsigned before=actions();
            down[code]=(ev.type==SDL_KEYDOWN);
            *pressed|=actions()&~before;
        }
    }
    /* Preserve short taps that started and ended within the same frame. */
    *held=actions()|*pressed;
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
    *held|=desktop_drive(&game);
#endif
    if (game.page==DRIVING && (*pressed&UI_BACK)) *pressed|=UI_START;
    return 1;
}

static SDL_AudioDeviceID open_audio(void) {
    SDL_AudioSpec requested={0};
    requested.freq=RATE;
    requested.format=AUDIO_S16SYS;
    requested.channels=2;
    requested.samples=512;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) return 0;
    return SDL_OpenAudioDevice(NULL,0,&requested,NULL,0);
}

static int mix(SDL_AudioDeviceID device) {
    app_mix(&game,audio);
    if (device && game.page==PAUSED) SDL_ClearQueuedAudio(device);
    if (!device) return 1;
    /* Bound latency on slower devices. Continue advancing the mixer even
       when there is no audio device or the output queue is full. */
    if (SDL_GetQueuedAudioSize(device)<3*sizeof audio &&
        SDL_QueueAudio(device,audio,app_samples(&game)*4)<0) return 0;
    if (SDL_GetAudioDeviceStatus(device)==SDL_AUDIO_PAUSED)
        SDL_PauseAudioDevice(device,0);
    return 1;
}

#ifndef STUNT_SDL_TEST
static void wait_frame(Uint64 start,unsigned count,Uint64 frequency) {
    Uint64 deadline=start+(Uint64)count*frequency/60;
    for (;;) {
        Uint64 now=SDL_GetPerformanceCounter();
        if (now>=deadline) return;
        Uint64 ms=(deadline-now)*1000/frequency;
        SDL_Delay((Uint32)(ms>1 ? ms-1 : 0));
    }
}
#else
#include "smoke.inc"
#endif

static int run(SDL_Renderer *renderer,SDL_Texture *texture,SDL_AudioDeviceID device) {
#ifndef STUNT_SDL_TEST
    Uint64 freq=SDL_GetPerformanceFrequency(),start=SDL_GetPerformanceCounter();
    unsigned count=0;
#endif
    for (;;) {
#ifdef STUNT_SDL_TEST
        if (!feed(device)) return 0;
#endif
        unsigned held,pressed;
        if (!poll(&held,&pressed) || !app_tick(&game,held,pressed,frame)) break;
        if (!mix(device)) return 0;
        SDL_Rect *src=NULL,*dst=NULL;
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
        int w,h;
        if(SDL_GetRendererOutputSize(renderer,&w,&h)<0)return 0;
        SDL_Rect view=desktop_view(w,h,game.page==INTRO);
        /* INTRO.JAM has encoded black rows above and below the image. */
        SDL_Rect active={0,45,WIDTH,441};
        if(game.page==INTRO)src=&active;
        dst=&view;
#endif
        if (SDL_UpdateTexture(texture,NULL,frame+2*STRIDE+120,STRIDE*4)<0 ||
            SDL_RenderClear(renderer)<0 ||
            SDL_RenderCopy(renderer,texture,src,dst)<0) return 0;
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
        draw_pointer(renderer,view);
#endif
        SDL_RenderPresent(renderer);
#ifndef STUNT_SDL_TEST
        count+=app_samples(&game)/800;
        wait_frame(start,count,freq);
        /* Disk loads may hold the main thread for several frames. Do not
           fast-forward through the course after a long stall. */
        Uint64 now=SDL_GetPerformanceCounter();
        if (now>start+(Uint64)count*freq/60+freq/10) { start=now; count=0; }
#endif
    }
#ifdef STUNT_SDL_TEST
    return verify();
#else
    return 1;
#endif
}

int main(int argc,char **argv) {
    if (argc>2) { fprintf(stderr,"Usage: %s [STUNT-data-directory]\n",argv[0]); return 2; }
    const char *root=argc==2 ? argv[1] : ".";
    SDL_SetMainReady();
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    SDL_Texture *texture=NULL;
    SDL_AudioDeviceID device=0;
    int status=1;
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)<0) goto error;
    window=SDL_CreateWindow("Stunt Track Driver",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
                            WIDTH,HEIGHT,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) goto error;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer)goto error;
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
    mouse_window=window;
    SDL_ShowCursor(SDL_ENABLE);
#else
    if(SDL_RenderSetLogicalSize(renderer,WIDTH,HEIGHT)<0)goto error;
#endif
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ABGR8888,
                              SDL_TEXTUREACCESS_STREAMING,WIDTH,HEIGHT);
    if (!texture || SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_NONE)<0) goto error;
    if (!app_open(&game,root)) {
        fprintf(stderr,"Check DATA, MENUDATA and SAVES in %s\n",root);
        goto done;
    }
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
    load_pointer(renderer);
#endif
    device=open_audio();
    if (!device) fprintf(stderr,"Audio unavailable: %s\n",SDL_GetError());
    status=run(renderer,texture,device) ? 0 : 1;
    app_close();
    if (!status) goto done;
error:
    fprintf(stderr,"SDL: %s\n",SDL_GetError());
done:
    if (device) SDL_CloseAudioDevice(device);
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
    SDL_ShowCursor(SDL_ENABLE);
    if(pointer_art)SDL_DestroyTexture(pointer_art);
#endif
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
