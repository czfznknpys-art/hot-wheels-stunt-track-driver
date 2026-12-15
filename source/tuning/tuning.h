#ifndef STUNT_TUNING_H
#define STUNT_TUNING_H
#include "../race/race.h"

/* Use the numeric car suffix directly (car01 through car12, plus car00). */
void tune_car(Race *s, int car);
const char *car_model_path(int car);
#endif
