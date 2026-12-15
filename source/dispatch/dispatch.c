#include "dispatch.h"
#include <stdio.h>

_Static_assert(sizeof(DispatchWheel) == 20, "wheel.dat requires 20-byte rows");

static MenuScene *scene(DispatchMenu *m) { return &m->scenes[m->active]; }

static uint32_t step(DispatchMenu *m, MenuCommand cmd) {
    return (uint32_t)m->call(m->user, cmd, 0, 0, 0, 0);
}

static void background(DispatchMenu *m) {
    MenuScene *s = scene(m);
    if (s->background)
        m->call(m->user, MENU_BACKGROUND, s->width, s->height, s->background, m->framebuffer);
}

static void sprite(DispatchMenu *m, int32_t x, int32_t y, uint32_t frame, uint32_t dest) {
    m->call(m->user, MENU_SPRITE, (uint32_t)x, (uint32_t)y, frame, dest);
}

static void choose(DispatchMenu *m) {
    static const int32_t x[] = {106, 318, 532};
    step(m, MENU_FINISH_MENU);
    m->call(m->user, MENU_CHOICES, m->framebuffer, 0, 0, 0);
    uint32_t hit = step(m, MENU_HIT_TEST);
    m->call(m->user, MENU_HIGHLIGHT, m->framebuffer, 0, 0, 0);
    if (hit <= INT32_MAX && m->pressed) {
        m->call(m->user, MENU_SOUND, 4, 0, 0, 0);
        m->call(m->user, MENU_SELECT_ITEM, hit, 0, 0, 0);
        m->selected = 1;
    }
    uint32_t dest = m->framebuffer;
    for (int i = 0; i < 3; ++i)
        if (m->icons) sprite(m, x[i], 240, m->icons[i], dest);
    for (int32_t i = 0; i < scene(m)->count; ++i) {
        DispatchObject *o = &scene(m)->objects[i];
        sprite(m, o->x, o->y, o->frames[o->current], m->framebuffer);
    }
}

static void unlock(DispatchMenu *m) {
    m->call(m->user, MENU_RELEASE_EFFECT, m->effect, 0, 0, 0);
    m->effect = 0;
    m->wheels[m->pending].enabled = 1;
    m->busy = 0;
    uintptr_t file = m->call(m->user, MENU_OPEN_WHEELS,
                             (uintptr_t)"saves\\wheel.dat", (uintptr_t)"wb", 0, 0);
    if (file) {
        m->call(m->user, MENU_WRITE_WHEELS, (uintptr_t)m->wheels, 1, m->wheel_bytes, file);
        m->call(m->user, MENU_CLOSE_WHEELS, file, 0, 0, 0);
    }
    m->pending = -1;
    m->running = 0;
}

static void wheel_menu(DispatchMenu *m) {
    for (int32_t i = 0; i < m->wheel_count; ++i) {
        DispatchWheel *w = &m->wheels[i];
        if (w->enabled)
            sprite(m, w->x, w->y, m->wheel_frames[w->frame], m->framebuffer);
    }
    step(m, MENU_WHEEL_STEP);
    if (m->running) {
        uint32_t deadline = m->start + scene(m)->duration;
        if (step(m, MENU_CLOCK_MS) < deadline) {
            if (m->cue) {
                m->call(m->user, MENU_SOUND, 5, 0, 0, 0);
                m->cue = 0;
            }
            deadline = m->start + scene(m)->duration;
            if (step(m, MENU_CLOCK_MS) + 2500u < deadline)
                step(m, MENU_EARLY_EFFECT);
            step(m, MENU_EFFECT_A);
            step(m, MENU_EFFECT_B);
        } else {
            unlock(m);
        }
    }
    step(m, MENU_WHEEL_END);
}

static void blackout(DispatchMenu *m) {
    if (m->framebuffer)
        m->call(m->user, MENU_CLEAR_BUFFER, m->framebuffer, 0, 640 * 480, 0);
    step(m, MENU_BLACK_PALETTE);
    step(m, MENU_PRESENT);
}

static void victory(DispatchMenu *m) {
    char path[256];
    snprintf(path, sizeof(path), "%s\\win.jam", m->video_dir);
    const char *audio = m->audio_a || m->audio_b ? "data\\win.sig" : "data\\win.sag";
    blackout(m);
    m->call(m->user, MENU_PLAY_VIDEO, (uintptr_t)path, (uintptr_t)audio, 0, 0);
    m->call(m->user, MENU_SOUNDTRACK, 10, 0, 0, 0);
    m->audio_time = step(m, MENU_AUDIO_TIME);
    DispatchObject *objects = scene(m)->objects;
    if (m->reset_two) objects[2].initial = objects[2].current = 0;
    if (m->reset_five) objects[5].initial = objects[5].current = 0;
    blackout(m);
    m->call(m->user, MENU_SET_PALETTE, scene(m)->palette, 0, 0, 0);
    background(m);
    objects = scene(m)->objects;
    for (int32_t i = 0; i < m->animation_count; ++i) {
        objects[i].current = objects[i].initial;
        m->animations[i] = (MenuAnimation){0, 0};
    }
    m->progress = 1;
    step(m, MENU_OBJECTS);
    step(m, MENU_PRESENT);
    m->playing = m->track;
    m->call(m->user, MENU_RESUME_AUDIO, m->playing, 0, 0, 0);
    m->audio_time = 0;
    if (!m->audio_a) step(m, MENU_UPDATE_AUDIO);
    m->progress = 1;
}

void dispatch_frame(DispatchMenu *m) {
    uint32_t kind = scene(m)->kind;
    if (kind > 7) return;
    background(m);
    if (kind == 2) {
        choose(m);
    } else {
        if (kind == 1) step(m, MENU_CONGRATS);
        step(m, MENU_OBJECTS);
        switch (kind) {
        case 3: step(m, MENU_GARAGE); break;
        case 4:
            step(m, MENU_CAR_SELECT);
            if (m->progress > 6) victory(m);
            break;
        case 5: step(m, MENU_EDITOR); break;
        case 6: case 7: wheel_menu(m); break;
        }
        if (kind != 3 || !m->blocked) step(m, MENU_FINISH_MENU);
    }
    scene(m)->counter++;
}
