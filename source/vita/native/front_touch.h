#pragma once
#include <psp2/touch.h>
#include "menu_touch.h"

static SceTouchPanelInfo panel;
static int touch_enabled;

static void front_init(void){
    touch_enabled=sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT,&panel)>=0 &&
        panel.maxDispX>panel.minDispX && panel.maxDispY>panel.minDispY &&
        sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START)>=0;
}

static unsigned drive_zone(int x,int y){
    if(y<135)return x<240?UI_L:x>=400?UI_R:0;
    if(x<300)return x<150?UI_LEFT:UI_RIGHT;
    if(x>=340)return y<305?UI_SQUARE:UI_OK;
    return 0;
}

int game_pitch_ready(void);
enum { AIR_FRONT=1,AIR_BACK=2,AIR_LEFT=4,AIR_RIGHT=8 };
static unsigned air_hit;
static int car_in_air(void){
    return app.page==DRIVING && !app.launching && app.race_tick &&
           !app.info[11] && app.info[12]>0;
}

/* The chase camera uses heading 2048. Negative pitch lowers the nose. */

static void apply_flip(unsigned *held,unsigned direction){
    *held&=~(UI_UP|UI_DOWN|UI_OK|UI_SQUARE);
    if(!game_pitch_ready())return;
    if(direction==AIR_FRONT)*held|=UI_UP;
    if(direction==AIR_BACK)*held|=UI_DOWN;
}

/* Both axes may be held together. Touch wins on a shared axis. */
static void air_stick(int rx,int ry,unsigned *held){
    if(!config.stick || editing || !car_in_air())return;
    if(!(air_hit&(AIR_FRONT|AIR_BACK))){
        if(ry<64)apply_flip(held,AIR_FRONT);
        else if(ry>192)apply_flip(held,AIR_BACK);
    }
    if(!(air_hit&(AIR_LEFT|AIR_RIGHT))){
        if(rx<64)*held=(*held&~UI_R)|UI_L;
        else if(rx>192)*held=(*held&~UI_L)|UI_R;
    }
}

static void front_input(unsigned *held,unsigned *pressed){
    static int down,blocked,old_page,old_edit;
    SceTouchData data;
    if(!touch_enabled || sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1)<=0)return;
    if(!data.reportNum){down=blocked=0;return;}
    if(down && (old_page!=(int)app.page || old_edit!=editing))blocked=1;
    if(blocked)return;
    int tap=!down;
    down=1;
    old_page=app.page;
    old_edit=editing;
    for(unsigned i=0;i<data.reportNum && i<SCE_TOUCH_MAX_REPORT;i++){
        int px=data.report[i].x,py=data.report[i].y;
        if(px<panel.minDispX || px>panel.maxDispX || py<panel.minDispY || py>panel.maxDispY)continue;
        int sx=(px-panel.minDispX)*960/(panel.maxDispX-panel.minDispX+1);
        int sy=(py-panel.minDispY)*544/(panel.maxDispY-panel.minDispY+1);
        int x=sx*2/3,y=sy*15/17;
        if(editing){
            if(!tap)return;
            *pressed|=settings_tap(x,y);
            return;
        }
        if(!vita_wide){
            if(sx<120 || sx>=840 || sy<2 || sy>=542)continue;
            x=(sx-120)*8/9;
            y=(sy-2)*8/9;
        }
        if(app.page==DRIVING){
            if(tap && y<135 && x>=240 && x<400)*pressed|=UI_START;
            *held|=drive_zone(x,y);
        }else if(tap){
            *pressed|=menu_tap(&app,x,y);
            return;
        }
    }
}
