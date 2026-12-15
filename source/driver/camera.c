#include "camera.h"
#include <string.h>

static int bound(int x, int lo, int hi) {
    return x < lo ? lo : x > hi ? hi : x;
}

static int crop_left(int lane, int width) {
    if (width >= 400) return lane;
    if (width == 188) return bound(lane - 12, 0, 56) / 2;
    int border = 200 - width/2;
    int last = 79 - 2*border;
    return bound(lane - border, 0, last < 0 ? 0 : last);
}

// 0041a0cc reads through source row 240 in both single-height paths.
// A caller supplying an ordinary 240-row image gets just the available rows.
int camera_viewport(const Race *s, int width, const uint8_t *jam, size_t jam_bytes,
                    uint8_t *page, size_t page_bytes, int pitch) {
    if (!jam || !page || width <= 0 || pitch <= 0) return 0;
    int crop = crop_left(s->lane, width);
    int full = width != 188 && !s->inhibit4;
    int columns = full ? 320 : width == 188 ? pitch / 2 : pitch;
    size_t stride = full ? 1280u : (size_t)pitch;
    if (crop < 0 || columns > width || crop > width - columns) return 0;
    int rows = 0;
    while (rows < (full ? 240 : 241) && jam_bytes >= (size_t)width && page_bytes >= stride) {
        if (!full && width != 188) {
            memcpy(page, jam + crop, columns);
        } else {
            for (int i = 0; i < columns; ++i)
                page[i*2] = page[i*2+1] = jam[crop+i];
            if (full) memcpy(page+640, page, 640);
        }
        ++rows;
        jam += width;
        page += stride;
        jam_bytes -= width;
        page_bytes -= stride;
    }
    return rows;
}

// SAR rounds negative subpixels down, unlike signed C division.
static int pixel(int32_t coordinate) {
    return coordinate / 256 - (coordinate % 256 < 0);
}

// 00418e8c returns the shadow displacement, distinct from the car's height.
int camera_height(Camera *c, Race *s) {
    s->seed = s->seed == INT32_MAX ? INT32_MIN : s->seed + 1;
    if (!(s->seed & 3)) c->wobble = !c->wobble;
    int base = pixel(s->y) + c->wobble - 45;
    int offset;
    if (s->bias_enabled) {
        if (s->advance) s->bias_enabled += s->bias;
        offset = s->bias_enabled = bound(s->bias_enabled, -160, 260);
        c->z = 450 - offset;
    } else {
        int speed = s->display_speed;
        if (speed > 100) speed = 100 + (speed - 100) / 2;
        c->target = 380 + speed;
        if (!c->launch && s->advance) s->limit += bound(c->target - s->limit,-2,2);
        c->z = s->limit;
        offset = 453 - s->limit - (s->limit - 380)/8;
    }
    c->height = c->y = base + 450 - c->z;
    if (s->inhibit4) c->z = (int)(c->z * 1.8);
    return offset;
}

static int project(Camera *c, Race *s) {
    int offset = camera_height(c, s);
    c->x = pixel(s->lateral);
    s->trail_y = c->height;
    if (s->inhibit4) {
        c->x /= 2;
        c->y /= 2;
    }
    return offset;
}

static void send(Camera *c, int service, int handle, int x, int y) {
    if (c->call) c->call(c, service, handle, x, y);
}

static void instruments(Camera *c, Race *s) {
    static const int cycle[3][8] = {
        {16,16,15,15,15,16,16,16},
        {16,16,15,14,14,15,16,16},
        {16,15,16,15,16,15,16,15}
    };
    int scale = s->inhibit4 ? 2 : 1;
    if (s->analog && c->cursor)
        send(c, CAMERA_SPRITE, c->cursor[2], s->axis/scale, s->axis_y/scale);

    int ms = s->elapsed_ms;
    if (s->timed) {
        ms = s->target_ms - ms;
        s->remaining = ms = ms < 0 ? 0 : ms;
    }
    int sec = ms/1000;
    if (sec > 599) sec = 599;
    c->minutes = sec/60;
    c->tens = sec%60/10;
    c->seconds = sec%10;

    const int32_t *hud = s->inhibit4 ? c->small_hud : c->hud;
    if (!hud) return;
    int bar = s->display_speed/3;
    if (bar > 28) bar = (bar > 31 ? 34 : 30) + (s->frame & 3);
    int logo = 16;
    if (s->combo && s->tricks >= 50)
        logo = cycle[(s->tricks >= 75) + (s->tricks >= 100)][s->frame & 7];
    send(c, CAMERA_SPRITE, hud[logo], 99/scale, 450/scale);
    send(c, CAMERA_SPRITE, hud[17], 317/scale, 450/scale);
    send(c, CAMERA_SPRITE, hud[18], 534/scale, 450/scale);
    send(c, CAMERA_SPRITE, hud[c->minutes], 521/scale, 448/scale);
    send(c, CAMERA_SPRITE, hud[c->tens], 559/scale, 448/scale);
    send(c, CAMERA_SPRITE, hud[c->seconds], 591/scale, 448/scale);
    if (c->marker) {
        send(c, CAMERA_SPRITE, hud[c->marker], 110/scale, 220/scale);
        send(c, CAMERA_SPRITE, hud[c->marker], 530/scale, 220/scale);
    }
    send(c, CAMERA_SPRITE, hud[28+bar], 317/scale, s->inhibit4 ? 231 : 461);
}

void camera_frame(Camera *c, Race *s) {
    ++c->count;
    int offset = project(c, s);
    c->pitch = s->pitch;
    c->heading = 2048;
    c->roll = s->roll;
    if (!s->crashed) {
        c->crash_count = 0;
        c->shadow_x = c->x;
        c->shadow_y = s->ground - 6 + offset;
        c->shadow_z = c->z + 1;
        if (c->shadow_y > 440) c->shadow_y += 100;
        if (s->inhibit4) c->shadow_y /= 2;
        send(c, CAMERA_TRACK_EFFECTS, 0, 0, 0);
        send(c, CAMERA_MODEL, 0, 0, 0);
        c->shade = bound(-s->reserved,-8,7);
        send(c, CAMERA_SHADE, c->model, c->shade, 0);
        send(c, CAMERA_SHADE, c->shadow, bound(c->shade-1,-7,-1), 0);
    } else if (s->start_flag > 0) {
        c->shadow_y = 960;
        ++c->crash_count;
        c->x += s->impact[0];
        c->y += s->impact[1];
        c->z += s->impact[2];
    }
    instruments(c, s);
    if (c->overlay) send(c, CAMERA_OVERLAY, 0, 0, 0);
}

// Host compatibility: the game adapter draws its own crash, overlay and HUD.
static Camera viewport;
void car_camera_reset(void) { viewport.wobble = 0; }
void car_camera(Race *s, int jam_width, int *crop, int *x, int *y) {
    *crop = crop_left(s->lane, jam_width);
    project(&viewport, s);
    *x = viewport.x;
    *y = viewport.y;
}
