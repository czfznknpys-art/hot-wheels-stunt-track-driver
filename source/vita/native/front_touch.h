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

static int car_in_air(void){
    return app.page==DRIVING && !app.launching && app.race_tick &&
           !app.info[11] && app.info[12]>0;
}

#include "front_air.h"
void vita_car_center(int *x,int *y);

static void front_input(unsigned *held,unsigned *pressed){
    static int down,blocked,old_page,old_edit;
    SceTouchData data;
    front_air.active=0;
    if(!touch_enabled || sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1)<=0)return;
    front_contacts(&data);
    if(!data.reportNum){down=blocked=0;front_remember(&data);return;}
    if(down && (old_page!=(int)app.page || old_edit!=editing))blocked=1;
    if(blocked)return;
    int cx=0,cy=0;
    int gesture=config.air && !editing && car_in_air();
    if(gesture)vita_car_center(&cx,&cy);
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
            if(front_capture(data.report[i].id,x,y,cx,cy,gesture))continue;
            if(tap && y<135 && x>=240 && x<400)*pressed|=UI_START;
            *held|=drive_zone(x,y);
        }else if(tap){
            *pressed|=menu_tap(&app,x,y);
            return;
        }
    }
    front_remember(&data);
}
