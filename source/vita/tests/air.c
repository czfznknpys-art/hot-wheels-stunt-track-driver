/* Host regression test. No Vita SDK or game data required. */
#include <stdint.h>
#include <string.h>
#include <assert.h>
#define SCE_TOUCH_MAX_REPORT 6
typedef struct {int id,x,y;} Finger;
typedef struct {unsigned reportNum; Finger report[6];} SceTouchData;
static struct {int stick;} config={1};
static int editing,airborne=1;
static int car_in_air(void){return airborne;}
#include "../native/rear_air.h"

int main(void){
    int32_t pitch=0,roll=0;
    SceTouchData d={2,{{1,100,100},{2,400,400}}};
    rear_motion(&d,100000);
    d.report[1].x+=160;
    d.report[1].y-=80;
    rear_motion(&d,120000);
    assert(vita_air_step(&pitch,&roll)==3 && roll<0 && pitch<0);
    int speed=-roll;
    assert(speed>200 && speed>flick_speed(160,80000));
    d.reportNum=1; /* A resting grip is not a catch. */
    rear_motion(&d,140000);
    vita_air_step(&pitch,&roll);
    assert(roll==-2*speed && -drag_air.roll<speed);
    int last=roll;
    d.reportNum=2;
    rear_motion(&d,160000);
    vita_air_step(&pitch,&roll);
    assert(roll==last && !drag_air.roll && !drag_air.pitch);
    air_stick(128,255,0);
    assert(vita_air_step(&pitch,&roll)==3 && roll<last);
    air_stick(255,128,128);
    assert(vita_air_step(&pitch,&roll)==2 && stick_pitch>0);
    air_stick(128,129,127);
    assert(!vita_air_step(&pitch,&roll));
    airborne=0;
    air_stick(255,0,0);
    assert(!vita_air_step(&pitch,&roll));
    assert(flick_speed(1800,1)==480 && flick_speed(-1800,1)==-480);
    return 0;
}
