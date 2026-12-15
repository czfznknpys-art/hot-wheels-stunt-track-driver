#pragma once
#include "app.h"
void pick_piece(const App *,int,int);
static unsigned menu_tap(App *a,int x,int y){
    int back=x<107 && y>358,go=x>528 && y>358;
    switch(a->page){
    case TITLE:
#if defined(__vita__) || defined(TEST_VITA_MENU)
        if(trophy_shelf_open())return UI_BACK;
        /* Both front touch and the rear cursor use this door region. */
        if(x>=0 && x<DOOR_RIGHT && y>=DOOR_TOP && y<480){
            a->choice=4;
            return UI_OK;
        }
        if(x>=SETTINGS_X && x<SETTINGS_X+SETTINGS_W && y>=SETTINGS_Y){
            int row=(y-SETTINGS_Y)/TITLE_STEP;
            if(row>=3 || (y-SETTINGS_Y)%TITLE_STEP>=SETTINGS_H)return 0;
            a->choice=title_order[row+3];
            return a->choice==TITLE_SETTINGS?UI_SELECT:a->choice==TITLE_TROPHIES?UI_SQUARE:UI_OK;
        }
        if(x<=445)return 0;
        a->choice=title_order[y<205?0:y<350?1:2];
#else
        if(x>445)a->choice=y<193?1:y<350?2:0;
        else if(back)a->choice=3;
        else if(y<380)a->choice=0;
#endif
        return UI_OK;
    case PRIX:return back?UI_BACK:UI_OK;
    case TRACKS:
        if(back)return UI_BACK;
        if(go)return UI_OK;
        if(y<135 && x>230 && x<310)return UI_TRIANGLE;
        if(x>=104 && x<530 && y>=155 && y<386){
            int i=(x-104)/142+(y>=270?3:0);
            if(a->available[i]){a->choice=i;a->course=i+1;return UI_OK;}
        }
        break;
    case CARS:
        if(back)return UI_BACK;
        if(go || (x<310 && y<357))return UI_OK;
        if(x>306 && y<401){
            int best=55*55;
            for(int i=0;i<12;i++){
                int dx=x-a->wheel[i].x,dy=y-a->wheel[i].y,d=dx*dx+dy*dy;
                if(d<best && a->wheel[i].enabled){a->choice=i;a->car=a->wheel[i].model;best=d;}
            }
        }
        break;
    case SLOTS:
        if(back)return UI_BACK;
        if(go)return UI_OK;
        if(x>100 && x<540 && y>=112 && y<=448){
            a->slot=a->choice=(x>=320)+2*(y>=278);
            return UI_OK;
        }
        break;
    case EDITOR:
        if(y>=428)return (unsigned[]){UI_BACK,UI_OK,UI_SQUARE,UI_START}[x/160];
        if(y<250)pick_piece(a,x,y);
        break;
    case PAUSED:
        if(y>=208 && y<337){a->choice=(y-208)/43;return UI_OK;}
        break;
    case OUTRO:case CREDITS:case RESULT:case INTRO:case VICTORY:return UI_OK;
    default:break;
    }
    return 0;
}
