#include "controls.h"

/* Coordinate arithmetic wraps in the original 32-bit registers. */
static int32_t add_coord(int32_t a, int32_t b) {
    uint32_t v = (uint32_t)a + (uint32_t)b;
    return v <= INT32_MAX ? (int32_t)v : -1 - (int32_t)(UINT32_MAX - v);
}

void reset_controls(Control *items, int32_t count) {
    for (int32_t i = 0; i < count; ++i) {
        Control *o = items + i;
        if (o->kind == 0 || (o->kind == 3 && o->frame == 2)) continue;
        o->frame = o->initial;
    }
}

int32_t hover_control(Control *items, int32_t count, float x, float y) {
    for (int32_t i = 0; i < count; ++i) {
        Control *o = items + i;
        int32_t w = o->sizes ? o->sizes[o->frame].width : o->width;
        int32_t h = o->sizes ? o->sizes[o->frame].height : o->height;
        int32_t left = o->x, top = o->y;
        if (o->kind != 4) {
            w /= 2;
            h /= 2;
            left = add_coord(left, -w);
            top = add_coord(top, -h);
        }
        if (left < (double)x && (double)x < add_coord(o->x, w) &&
            top < (double)y && (double)y < add_coord(o->y, h)) {
            if (o->kind == 103) return i;
            if (o->kind < 1 || o->kind > 4) continue;
            reset_controls(items, count);
            if (o->kind <= 2 || (o->kind == 3 && !o->frame))
                o->frame = 1;
            return i;
        }
        if (o->kind == 1 || o->kind == 2 || (o->kind == 3 && o->frame < 2))
            o->frame = 0;
    }
    return -1;
}

void finish_controls(ControlState *s, Control *items, int32_t count, float x, float y,
                     uint32_t (*ticks)(void), void (*activate)(int32_t)) {
    if (s->pending) return;
    int32_t hit = hover_control(items, count, x, y);
    if (hit < 0) return;
    if (items[hit].kind == 2 && s->primary && !s->dragging) {
        s->deadline = ticks() + 250u;
        s->event = (uint32_t)hit;
        s->pending = 1;
        return;
    }
    switch (items[hit].action) {
    case 0:
        if (s->primary) {
            if (s->dragging) s->dragged = (uint32_t)hit;
            else activate(hit);
        }
        break;
    case 2:
        activate(hit);
        break;
    case 3:
        if (s->secondary && s->allow_secondary) activate(hit);
        break;
    }
}

void clear_clicks(ControlState *s) {
    s->transient = s->secondary = s->primary = 0;
}

void reset_results(Control *items, ControlTime *times, int32_t count, uint32_t *progress) {
    for (int32_t i = 0; i < count; ++i) {
        items[i].frame = items[i].initial;
        times[i].seconds = times[i].active = 0;
    }
    *progress = 1;
}

void draw_results(Control *items, const ControlTime *times, int32_t count,
                  int32_t width, int32_t height, const uint32_t *digits, ControlDraw draw) {
    for (int32_t i = 0; i < count; ++i) {
        if (!times[i].active) continue;
        items[i].frame = 1;
        int32_t x = add_coord(times[i].x, width / 2);
        int32_t y = add_coord(times[i].y, height / 2);
        int32_t seconds = times[i].seconds;
        draw(x, y, digits[seconds / 60]);
        draw(add_coord(x, 10), y, digits[10]);
        draw(add_coord(x, 22), y, digits[seconds % 60 / 10]);
        draw(add_coord(add_coord(x, 22), width), y, digits[seconds % 10]);
    }
}

/* The original tests inclusive maximum coordinates, so the host must
   supply padding through byte 480*640+640 of the mask. */
int32_t mask_sample(const uint8_t *mask, int32_t ox, int32_t oy, int32_t dx, int32_t dy) {
    if (!mask) return -1;
    uint32_t x = (uint32_t)ox + (uint32_t)dx, y = (uint32_t)oy + (uint32_t)dy;
    return x <= 640 && y <= 480 && mask[y*640 + x] != 0;
}

int32_t wheel_hit(const uint8_t *mask, float x, float y) {
    if (!mask) return -1;
    uint8_t code = mask[(int32_t)y * 640 + (int32_t)x];
    return code && code <= 12 ? code - 1 : -1;
}

void scroll_editor(int32_t *ox, int32_t *oy, int32_t x, int32_t y) {
    if (x > add_coord(*ox, 580)) *ox = add_coord(x, -580);
    if (x < add_coord(*ox, 100)) *ox = add_coord(x, -100);
    if (y < add_coord(*oy, 180)) *oy = add_coord(y, -180);
    if (y > add_coord(*oy, 480)) *oy = add_coord(y, -480);
}

void set_variants(PieceChoice *pieces, int32_t count, int32_t variant) {
    for (int32_t i = 0; i < count; ++i) pieces[i].variant = variant;
}

int32_t piece_hit(const PieceChoice *pieces, int32_t count,
                  const ControlSize *sizes, float x, float y) {
    for (int32_t i = 0; i < count; ++i) {
        const PieceChoice *p = pieces + i;
        const PiecePosition *pos = p->positions + p->variant;
        ControlSize size = sizes[p->first + p->variant];
        int32_t left = add_coord(pos->x, pos->offset_x), top = add_coord(pos->y, pos->offset_y);
        if (left < (double)x && (double)x < add_coord(left, size.width) &&
            top < (double)y && (double)y < add_coord(top, size.height))
            return i;
    }
    return -1;
}

void draw_pieces(const PieceChoice *pieces, int32_t count, const ControlSize *sizes,
                 const uint32_t *frames, ControlDraw draw) {
    for (int32_t i = 0; i < count; ++i) {
        const PieceChoice *p = pieces + i;
        const PiecePosition *pos = p->positions + p->variant;
        int32_t index = p->first + p->variant;
        draw(add_coord(pos->x, sizes[index].width / 2), add_coord(pos->y, sizes[index].height / 2), frames[index]);
    }
}
