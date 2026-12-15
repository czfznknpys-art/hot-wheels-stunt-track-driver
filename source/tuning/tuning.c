#include "tuning.h"

/* 0041b8e7 through 0041bdca. Model loading is handled separately. */
typedef struct {
    int accel, max_rate, pitch, roll, thrust, speed;
    const char *model;
} CarTune;

static const CarTune cars[] = {
    {10, 320, 20, 200, 256, 100, "data\\car00"},
    {10, 320, 20, 200, 256, 100, "data\\car01"},
    { 1,   2,  0,   0, 170,  85, "data\\car02"},
    {10, 320, 20, 200, 256, 100, "data\\car03"},
    {10, 320, 20, 200, 256, 100, "data\\car04"},
    {10, 640, 80, 200, 256, 100, "data\\car05"},
    {10, 480, 60, 200, 384, 105, "data\\car06"},
    {10, 640, 80, 300, 256,  90, "data\\car07"},
    {10,  80,  5,  40, 128, 125, "data\\car08"},
    {10, 480, 60, 200, 384,  90, "data\\car09"},
    {10, 320, 20, 200, 512, 100, "data\\car10"},
    {10, 320, 20,  60, 256, 115, "data\\car11"},
    {10, 160, 10,  60, 512, 100, "data\\car12"}
};

const char *car_model_path(int car) {
    return (unsigned)car<13 ? cars[car].model : "data\\car";
}

void tune_car(Race *s, int car) {
    const CarTune *t=&cars[(unsigned)car<13 ? car : 0];
    s->car_type=car;
    s->accel=t->accel;
    s->max_rate=t->max_rate;
    s->pitch_step=t->pitch;
    s->roll_step=t->roll;
    s->thrust=t->thrust;
    s->top=t->speed*256;
    s->half_drag=s->turn_assist=(car==2);
    s->ramp_scale=s->top/256;
    s->coast_low=2*s->ramp_scale/3;
    s->coast_high=7*s->ramp_scale/8;
}
