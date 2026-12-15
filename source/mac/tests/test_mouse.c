/* Drive the actual SDL event loop with synthetic mouse input. */
#define main desktop_main
#include "../../portable/sdl/main.c"
#undef main
#include <assert.h>

static unsigned send_event(SDL_Event e){
    unsigned held,pressed;
    assert(SDL_PushEvent(&e)==1);
    assert(poll(&held,&pressed));
    assert(app_tick(&game,held,pressed,frame));
    return held;
}
static void click(int x,int y,int b){
    SDL_Event e={.button={.type=SDL_MOUSEBUTTONDOWN,.button=b,.x=x,.y=y}};
    send_event(e);e.type=SDL_MOUSEBUTTONUP;send_event(e);
}
int main(int argc,char **argv){
    assert(argc==2 && SDL_Init(SDL_INIT_EVENTS)==0);
    assert(app_open(&game,argv[1]));
    if(game.page==INTRO)click(350,230,1);
    assert(game.page==TITLE);
    int x=1000,y=540;
    assert(view_point(desktop_view(2000,1080,0),&x,&y) && x==360 && y==270);
    x=20;y=400;assert(!view_point(desktop_view(2000,1080,0),&x,&y));
    click(360,16,1);assert(!trophy_shelf_open());
    send_event((SDL_Event){.motion={.type=SDL_MOUSEMOTION,.x=610,.y=130}});
    assert(game.choice==1);
    send_event((SDL_Event){.key={.type=SDL_KEYDOWN,.keysym.scancode=SDL_SCANCODE_DELETE}});
    send_event((SDL_Event){.key={.type=SDL_KEYUP,.keysym.scancode=SDL_SCANCODE_DELETE}});
    assert(trophy_shelf_open());
    click(610,115,1);assert(!trophy_shelf_open() && game.page==TITLE);
    click(610,470,1);assert(game.page==TRACKS);
    click(196,241,1);assert(game.page==CARS && game.course==1);
    click(100,100,3);assert(game.page==TRACKS);
    click(100,100,3);assert(game.page==TITLE);
    click(610,130,1);assert(game.page==PRIX);
    click(100,100,3);assert(game.page==TITLE);
    click(602,300,1);assert(game.page==SLOTS);
    click(100,100,3);assert(game.page==TITLE);
    click(57,390,1);assert(game.page==CREDITS);
    click(100,100,1);assert(game.page==TITLE);
    app_close();
    game.page=DRIVING;
    SDL_Event e={.button={.type=SDL_MOUSEBUTTONDOWN,.button=1,.x=100,.y=180}};
    assert(desktop_event(&game,&e)==UI_UP && desktop_drive(&game)==(UI_UP|UI_LEFT));
    e.motion.type=SDL_MOUSEMOTION;e.motion.x=360;desktop_event(&game,&e);
    assert(desktop_drive(&game)==UI_UP);
    e.motion.x=665;desktop_event(&game,&e);assert(desktop_drive(&game)==(UI_UP|UI_RIGHT));
    e.button.type=SDL_MOUSEBUTTONDOWN;e.button.button=3;e.button.x=350;e.button.y=200;
    assert(desktop_event(&game,&e)==UI_DOWN && desktop_drive(&game)==UI_DOWN);
    e.window.type=SDL_WINDOWEVENT;e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    desktop_event(&game,&e);assert(desktop_drive(&game)==0);
    SDL_Quit();puts("PASS: Mac mouse menus, trophies, car selection, steering, brakes and focus loss");
}
