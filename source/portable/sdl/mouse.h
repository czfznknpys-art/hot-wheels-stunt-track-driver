#pragma once
#include "../engine/menu_touch.h"
#include "view.h"
static SDL_Window *mouse_window;
static int title_hit(int x,int y){
    if(x>=445 && x<640 && y>=0 && y<480)return y<193?1:y<350?2:0;
    if(x>=0 && x<116 && y>=330 && y<374)return 3;
    if(x>=0 && x<95 && y>=389 && y<480)return 4;
    return -1;
}
static int pointer_position(const App *a,int *x,int *y){
    int w=WIDTH,h=HEIGHT;
    if(mouse_window)SDL_GetWindowSize(mouse_window,&w,&h);
    return view_point(desktop_view(w,h,a->page==INTRO),x,y);
}

/* SDL supplies logical renderer coordinates, including on Retina displays. */
static unsigned mouse_buttons;
static int mouse_x;
static unsigned desktop_click(App *a,int x,int y){
    if(a->page==TITLE){
        if(trophy_shelf_open())return UI_BACK;
        int id=title_hit(x,y);
        if(id<0)return 0;
        a->choice=id;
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
    if(e->type==SDL_MOUSEMOTION){
        int x=e->motion.x,y=e->motion.y;
        int inside=pointer_position(a,&x,&y);
        mouse_x=x;
        if(inside && !trophy_shelf_open()){
            int cx=x*640/WIDTH,cy=y*480/HEIGHT;
            if(a->page==TITLE){
                int id=title_hit(cx,cy);
                if(id>=0)a->choice=id;
            }else if(a->page==PAUSED && cx>=165 && cx<475 && cy>=208 && cy<337)
                a->choice=(cy-208)/43;
            else if(a->page==TRACKS && cx>=104 && cx<530 && cy>=155 && cy<386){
                int i=(cx-104)/142+(cy>=270?3:0);
                if(a->available[i]){a->choice=i;a->course=i+1;}
            }
        }
    }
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
    if(!pointer_position(a,&x,&y))return 0;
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

/* Draw the original disc cursor after the frame so it never alters a menu
   or a cached background. Its hotspot is (1,1) in the 17x17 sprite. */
static SDL_Texture *pointer_art;
static void load_pointer(SDL_Renderer *renderer){
    uint32_t saved[17][17];
    for(int y=0;y<17;y++){
        memcpy(saved[y],canvas+640*y,sizeof saved[y]);
        memset(canvas+640*y,0,sizeof saved[y]);
    }
    if(sprite("MOUSE",0,8,8)){
        pointer_art=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ABGR8888,
                                      SDL_TEXTUREACCESS_STATIC,17,17);
        if(pointer_art && (SDL_UpdateTexture(pointer_art,NULL,canvas,640*4)<0 ||
           SDL_SetTextureBlendMode(pointer_art,SDL_BLENDMODE_BLEND)<0)){
            SDL_DestroyTexture(pointer_art);
            pointer_art=NULL;
        }
    }
    for(int y=0;y<17;y++)memcpy(canvas+640*y,saved[y],sizeof saved[y]);
}
static void draw_pointer(SDL_Renderer *renderer,SDL_Rect view){
    static int hidden;
    int x,y;
    SDL_GetMouseState(&x,&y);
    int active=pointer_art && SDL_GetMouseFocus()==mouse_window &&
               pointer_position(&game,&x,&y);
    if(active!=hidden){
        SDL_ShowCursor(active?SDL_DISABLE:SDL_ENABLE);
        hidden=active;
    }
    if(!active || game.page==INTRO || game.page==OUTRO)return;
    SDL_Rect dst={view.x+x*view.w/WIDTH-view.w/640,
                  view.y+y*view.h/HEIGHT-view.h/480,
                  (17*view.w+320)/640,(17*view.h+240)/480};
    SDL_RenderSetClipRect(renderer,&view);
    SDL_RenderCopy(renderer,pointer_art,NULL,&dst);
    SDL_RenderSetClipRect(renderer,NULL);
}
