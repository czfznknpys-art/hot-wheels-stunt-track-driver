#pragma once
/* Use the last displayed car center. Keep the steering, pedal and pause
   zones at the edges. A captured finger stays captured until lift,
   even if the car lands or the swipe crosses another button. */
static int front_car_zone(int x,int y,int cx,int cy){
    if(x<150 || x>=490 || y<135)return 0;
    return x>=cx-112 && x<=cx+112 && y>=cy-92 && y<=cy+70;
}
static struct {
    int owner,active,x,y;
    int previous[SCE_TOUCH_MAX_REPORT];
    unsigned count;
} front_air={.owner=-1};

static void front_contacts(const SceTouchData *data){
    int present=0;
    front_air.active=0;
    for(unsigned i=0;i<data->reportNum && i<SCE_TOUCH_MAX_REPORT;i++)
        if(data->report[i].id==front_air.owner)present=1;
    if(!present)front_air.owner=-1;
}

static int front_capture(int id,int x,int y,int cx,int cy,int enabled){
    if(front_air.owner<0 && enabled && front_car_zone(x,y,cx,cy)){
        for(unsigned i=0;i<front_air.count;i++)
            if(front_air.previous[i]==id)return 0;
        front_air.owner=id;
    }
    if(front_air.owner!=id)return 0;
    front_air.active=enabled;
    front_air.x=x*3;
    front_air.y=y*9/4;
    return 1;
}

static void front_remember(const SceTouchData *data){
    front_air.count=0;
    for(unsigned i=0;i<data->reportNum && i<SCE_TOUCH_MAX_REPORT;i++)
        front_air.previous[front_air.count++]=data->report[i].id;
}
