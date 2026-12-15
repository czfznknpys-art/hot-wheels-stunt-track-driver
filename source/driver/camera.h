#ifndef STUNT_CAMERA_H
#define STUNT_CAMERA_H
#include "../race/race.h"
#include <stddef.h>

typedef struct Camera Camera;
enum CameraEvent {
    CAMERA_TRACK_EFFECTS=0x41c724, CAMERA_MODEL=0x41902c, CAMERA_SHADE=0x42fc1c,
    CAMERA_SPRITE=0x410544, CAMERA_OVERLAY=0x419d48
};
typedef void (*CameraCall)(Camera *camera, int service, int handle, int x, int y);
struct Camera {
    int32_t launch; // 005f7288
    int32_t wobble; // 005f7290
    int32_t target; // 005f7380
    int32_t height; // 005f734c
    int32_t x; // 004804f0
    int32_t y; // 004804f4
    int32_t z; // 004804f8
    int32_t shadow_x; // 004804fc
    int32_t shadow_y; // 00480500
    int32_t shadow_z; // 00480504
    int32_t count; // 005d3d34
    int32_t pitch; // 005d3bec
    int32_t heading; // 005d3bf0
    int32_t roll; // 005d3bf4
    int32_t shade; // 005d3bf8
    int32_t crash_count; // 005d3bfc
    int32_t seconds; // 005f730c
    int32_t tens; // 005f7310
    int32_t minutes; // 005f7314
    int32_t marker; // 005f7280
    int32_t overlay; // 005f7590
    int32_t model; // 00480f40
    int32_t shadow; // 00480f44
    const int32_t *hud, *small_hud, *cursor;
    CameraCall call;
};

int camera_height(Camera *c, Race *s);
void camera_frame(Camera *c, Race *s);
int camera_viewport(const Race *s, int width, const uint8_t *jam, size_t jam_bytes,
                    uint8_t *page, size_t page_bytes, int pitch);
void car_camera(Race *s, int jam_width, int *crop, int *x, int *y);
void car_camera_reset(void);
#endif
