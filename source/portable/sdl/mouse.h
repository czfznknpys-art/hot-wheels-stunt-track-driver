#pragma once
#include "../engine/menu_touch.h"

/* SDL supplies logical renderer coordinates, including on Retina displays. */
static unsigned mouse_buttons;
static int mouse_x;
static unsigned desktop_click(App *a,int x,int y){
    if(a->page==TITLE){
        if(trophy_shelf_open())return UI_BACK;
        if(y<28 && x>=183 && x<457)return UI_SQUARE;
        if(x>=445 && y>=26)a->choice=y<193?1:y<350?2:0;
        else if(x<116 && y>=330 && y<374)a->choice=3;
        else if(x<89 && y>=389)a->choice=4;
        else if(x<137 || x>=419 || y<430 || y>=458)return 0;
        return UI_OK;
    }
    if(a->page==TRACKS && y>=112 && y<140 && x>=206 && x<434)
        return a->available[5]?UI_TRIANGLE:0;
    if(a->page==PAUSED && (x<165 || x>=475))return 0;
    if(a->page==EDITOR && y>=428){
        if(y<449)return 0;
        return (unsigned[]){UI_BACK,UI_OK,UI_SQUARE,UI_START}[x/160];
    }
    if(a->page==CARS && x>=292 && x<=550 && y>=410 && y<=447)return UI_OK;
    return menu_tap(a,x,y);
}
static unsigned desktop_event(App *a,const SDL_Event *e){
    if(e->type==SDL_WINDOWEVENT && e->window.event==SDL_WINDOWEVENT_FOCUS_LOST)
        mouse_buttons=0;
    if(e->type==SDL_MOUSEMOTION)mouse_x=e->motion.x;
    if(e->type==SDL_MOUSEWHEEL && e->wheel.y && a->page!=DRIVING &&
       a->page!=INTRO && !trophy_shelf_open()){
        int up=e->wheel.y>0;
        if(e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED)up=!up;
        return up?UI_LEFT:UI_RIGHT;
    }
    if(e->type!=SDL_MOUSEBUTTONDOWN && e->type!=SDL_MOUSEBUTTONUP)return 0;
    int b=e->button.button;
    if(b!=SDL_BUTTON_LEFT && b!=SDL_BUTTON_RIGHT && b!=SDL_BUTTON_MIDDLE)return 0;
    if(e->type==SDL_MOUSEBUTTONUP){mouse_buttons&=~SDL_BUTTON(b);return 0;}
    int x=e->button.x,y=e->button.y;
    if(x<0 || x>=WIDTH || y<0 || y>=HEIGHT)return 0;
    if(a->page==DRIVING){
        if(b==SDL_BUTTON_MIDDLE)return UI_START;
        mouse_buttons|=SDL_BUTTON(b);mouse_x=x;
        return b==SDL_BUTTON_LEFT?UI_UP:UI_DOWN;
    }
    if(b==SDL_BUTTON_RIGHT)return UI_BACK;
    if(b==SDL_BUTTON_LEFT)return desktop_click(a,x*640/WIDTH,y*480/HEIGHT);
    return 0;
}
static unsigned desktop_drive(const App *a){
    if(a->page!=DRIVING){mouse_buttons=0;return 0;}
    if(mouse_buttons&SDL_BUTTON_RMASK)return UI_DOWN;
    if(!(mouse_buttons&SDL_BUTTON_LMASK))return 0;
    return UI_UP|(mouse_x<WIDTH*2/5?UI_LEFT:mouse_x>=WIDTH*3/5?UI_RIGHT:0);
}
