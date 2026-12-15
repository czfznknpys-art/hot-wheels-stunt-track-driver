#ifndef STUNT_LIVE_CAR_H
#define STUNT_LIVE_CAR_H
#include <stdint.h>

int car_load(const char *name,const void *bmp,unsigned bmp_size,
             const void *mmd,unsigned mmd_size);
void car_unload(void);
void car_draw(uint8_t *rgba,int width,int height,int x,int y,
              int pitch,int roll,int yaw,int size);
/* Race coordinates are object position and angles from 004180d4.
   pose = x, y, pitch, roll, heading, depth. A zero depth hides the car. */
const uint8_t *car_pose_indices(const int pose[6],uint32_t colors[256]);
void car_draw_pose(uint8_t *rgba, const int pose[6]);
#endif
