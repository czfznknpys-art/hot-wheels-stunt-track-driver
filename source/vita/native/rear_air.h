#pragma once

/* Anchor each finger separately so a resting grip does not block a swipe.
   Lock to the first finger that moves beyond the dead zone. */
typedef struct { int id,x,y; } AirContact;
static struct {
    AirContact points[SCE_TOUCH_MAX_REPORT];
    unsigned count,direction,last_move;
    int owner;
} drag_air;

static unsigned drag_axis(int delta,unsigned neg,unsigned pos){
    int limit=(drag_air.direction&(neg|pos))?32:64;
    return delta<=-limit?neg:delta>=limit?pos:0;
}

static void rear_motion(const SceTouchData *data,unsigned now,unsigned *held){
    AirContact next[SCE_TOUCH_MAX_REPORT];
    unsigned count=0,dir=0;
    int found=0;
    for(unsigned i=0;i<data->reportNum && i<SCE_TOUCH_MAX_REPORT;i++){
        int id=data->report[i].id,x=data->report[i].x,y=data->report[i].y;
        AirContact origin={id,x,y};
        for(unsigned j=0;j<drag_air.count;j++)
            if(drag_air.points[j].id==id){origin=drag_air.points[j];break;}
        if(!found && (!drag_air.direction || id==drag_air.owner)){
            dir=drag_axis(x-origin.x,AIR_LEFT,AIR_RIGHT) |
                drag_axis(y-origin.y,AIR_FRONT,AIR_BACK);
            if(dir || drag_air.direction){
                found=1;
                drag_air.owner=id;
            }
        }else origin=(AirContact){id,x,y};
        next[count++]=origin;
    }
    memcpy(drag_air.points,next,count*sizeof *next);
    drag_air.count=count;
    /* A quick flick must last through the throttle-release frame. */
    if(found)drag_air.last_move=now;
    else if(!count && now-drag_air.last_move<100000u)dir=drag_air.direction;
    drag_air.direction=air_hit=dir;
    if(dir&(AIR_FRONT|AIR_BACK))apply_flip(held,dir&(AIR_FRONT|AIR_BACK));
    if(dir&AIR_LEFT)*held=(*held&~UI_R)|UI_L;
    if(dir&AIR_RIGHT)*held=(*held&~UI_L)|UI_R;
}
