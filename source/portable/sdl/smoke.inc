/* Test-only SDL event replay. Use smoke.sh so saves are isolated. */
static unsigned ticks,outro_frames,mask,active_blocks,inputs;
static FILE *replay;
static int sent_pause,saw_pause,saw_result;
static int inject(SDL_Scancode code,int active) {
    SDL_Event ev={0};
    ev.type=active ? SDL_KEYDOWN : SDL_KEYUP;
    ev.key.state=active ? SDL_PRESSED : SDL_RELEASED;
    ev.key.keysym.scancode=code;
    return SDL_PushEvent(&ev)==1;
}
static int tap(SDL_Scancode code) {
    return inject(code,1) && inject(code,0);
}
static int drive_mask(unsigned next) {
    static const SDL_Scancode keys[]={SDL_SCANCODE_LEFT,SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,
                                      SDL_SCANCODE_RIGHT,SDL_SCANCODE_Z,SDL_SCANCODE_X};
    for (unsigned i=0;i<6;i++)
        if ((mask^next)&(1u<<i))
            if (!inject(keys[i],next&(1u<<i))) return 0;
    mask=next;
    return 1;
}
static int feed(SDL_AudioDeviceID device) {
    if (!device || ++ticks>8000) return 0;
    for (unsigned i=0;i<2*app_samples(&game);i++)
        if (audio[i]) { ++active_blocks; break; }
    if (!replay) {
        if (game.page!=INTRO || !SDL_getenv("STUNT_REPLAY")) return 0;
        replay=fopen(SDL_getenv("STUNT_REPLAY"),"rb");
        if (!replay) return 0;
        return 1;
    }
    switch (game.page) {
    case INTRO:return tap(SDL_SCANCODE_RETURN);
    case TITLE:return tap(game.choice ? SDL_SCANCODE_RETURN : SDL_SCANCODE_DOWN);
    case PRIX:return tap(SDL_SCANCODE_RETURN);
    case CARS:return tap(game.car==1 ? SDL_SCANCODE_RETURN : SDL_SCANCODE_RIGHT);
    case DRIVING:
        if (game.launching) {
            if (!sent_pause) {
                sent_pause=1;
                return tap(SDL_SCANCODE_ESCAPE);
            }
            return 1;
        } else {
            if(game.race_tick&1)return 1;
            int next=fgetc(replay);
            if (next==EOF) return 0;
            ++inputs;
            return drive_mask((unsigned)next);
        }
    case PAUSED:
        saw_pause=1;
        return tap(SDL_SCANCODE_P);
    case OUTRO:
        ++outro_frames;
        return drive_mask(0);
    case RESULT:{
        SDL_Event quit={0};
        quit.type=SDL_QUIT;
        saw_result=1;
        return SDL_PushEvent(&quit)==1;
    }
    default:return 0;
    }
}
static int verify(void) {
    int exhausted=fgetc(replay)==EOF;
    fclose(replay);
    int ok=exhausted && saw_pause && saw_result && inputs==1973 && game.outro_frames==215 &&
           game.page==RESULT && game.success && !game.save_error && game.info[8]==66707 &&
           game.medal==2 && active_blocks>100;
    printf("SDL replay: %u inputs, %u audible blocks, pause %d, %u outro ticks, "
           "%d ms, medal %d, %s\n",inputs,active_blocks,saw_pause,outro_frames,
           game.info[8],game.medal,ok ? "PASS" : "FAIL");
    return ok;
}
