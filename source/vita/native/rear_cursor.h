#pragma once
#include <psp2/touch.h>

/* Cursor coordinates and hit tests share the original 640x480 menu space. */
static struct {
    int x,y,enabled,ready,down,blocked,drag,id;
    int start_x,start_y,last_x,last_y,rem_x,rem_y;
    unsigned start_us;
    uint32_t pixels[17][17];
} cursor={.x=320,.y=240};

static int cursor_menu(void){
    if(editing)return 1;
    switch(app.page){
    case TITLE:case PRIX:case TRACKS:case CARS:case SLOTS:case EDITOR:
    case PAUSED:case CREDITS:case RESULT:return 1;
    default:return 0;
    }
}

/* Decode once, before the first screen draw. MOUSE.ASP has one 17 by
   17 frame with a (-1,-1) origin relative to the click point. */
static void cursor_init(void){
    for(int y=0;y<17;y++)memset(canvas+640*y,0,17*sizeof *canvas);
    cursor.ready=sprite("MOUSE",0,8,8);
    for(int y=0;y<17;y++){
        memcpy(cursor.pixels[y],canvas+640*y,sizeof cursor.pixels[y]);
        memset(canvas+640*y,0,sizeof cursor.pixels[y]);
    }
}

static int cursor_axis(int pos,int delta,int *rem,int limit){
    int total=*rem+delta;
    pos+=total/2;
    *rem=total%2;
    if(pos<0){*rem=0;return 0;}
    if(pos>limit){*rem=0;return limit;}
    return pos;
}

/* Ignore palm contacts and require release after switching contexts.
   Small finger tremors count as a click at the original position. */
static int cursor_sample(const SceTouchData *data,unsigned now,unsigned *pressed){
    if(data->reportNum!=1){
        int click=!data->reportNum && cursor.down && !cursor.blocked &&
                  !cursor.drag && now-cursor.start_us<=250000u;
        cursor.down=0;
        cursor.blocked=data->reportNum!=0;
        if(click && !*pressed){
            *pressed=editing?settings_tap(cursor.x,cursor.y):menu_tap(&app,cursor.x,cursor.y);
            return 1;
        }
        return 0;
    }
    if(cursor.blocked)return 0;
    int x=data->report[0].x,y=data->report[0].y,id=data->report[0].id;
    if(!cursor.down){
        cursor.down=1;cursor.drag=0;cursor.id=id;cursor.start_us=now;
        cursor.start_x=cursor.last_x=x;
        cursor.start_y=cursor.last_y=y;
        cursor.rem_x=cursor.rem_y=0;
        return 0;
    }
    if(id!=cursor.id){cursor.blocked=1;return 0;}
    int dx=x-cursor.start_x,dy=y-cursor.start_y;
    if(!cursor.drag && dx*dx+dy*dy<14*14)return 0;
    cursor.drag=1;
    int old_x=cursor.x,old_y=cursor.y;
    cursor.x=cursor_axis(old_x,x-cursor.last_x,&cursor.rem_x,639);
    cursor.y=cursor_axis(old_y,y-cursor.last_y,&cursor.rem_y,479);
    cursor.last_x=x;cursor.last_y=y;
    return cursor.x!=old_x || cursor.y!=old_y;
}

#include "rear_air.h"

static int rear_input(unsigned *pressed){
    static int context=-1;
    int driving=config.air && !editing && app.page==DRIVING;
    int active=driving || (config.rear && cursor.ready && cursor_menu());
    if(!driving || !car_in_air())memset(&drag_air,0,sizeof drag_air);
    int page=editing?-2:(int)app.page;
    if(context!=page || *pressed){
        cursor.down=0;cursor.blocked=1;context=page;
    }
    if(active!=cursor.enabled){
        cursor.down=0;cursor.blocked=1;
        if(sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK,active?
               SCE_TOUCH_SAMPLING_STATE_START:SCE_TOUCH_SAMPLING_STATE_STOP)<0){
            if(driving && car_in_air())rear_motion(&(SceTouchData){0},(unsigned)sceKernelGetSystemTimeWide());
            return 0;
        }
        cursor.enabled=active;
    }
    if(!active)return 0;
    SceTouchData data;
    if(sceTouchPeek(SCE_TOUCH_PORT_BACK,&data,1)<=0){
        if(driving && car_in_air())rear_motion(&(SceTouchData){0},(unsigned)sceKernelGetSystemTimeWide());
        return 0;
    }
    if(driving){
        if(car_in_air())rear_motion(&data,(unsigned)sceKernelGetSystemTimeWide());
        return 0;
    }
    return cursor_sample(&data,(unsigned)sceKernelGetSystemTimeWide(),pressed);
}

static void draw_cursor(uint32_t *dst){
    if(!config.rear || !cursor.ready || !cursor_menu())return;
    int wide=editing || vita_wide;
    int width=wide?960:720,height=wide?544:540;
    int left=cursor.x-1,top=cursor.y-1;
    int x0=left<0?0:(left*width+639)/640;
    int y0=top<0?0:(top*height+479)/480;
    for(int y=y0;y<height && y*480/height<top+17;y++){
        int sy=y*480/height-top;
        for(int x=x0;x<width && x*640/width<left+17;x++){
            uint32_t c=cursor.pixels[sy][x*640/width-left];
            if(c)dst[(y+(544-height)/2)*960+x+(960-width)/2]=c;
        }
    }
}
