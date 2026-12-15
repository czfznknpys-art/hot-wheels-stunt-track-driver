#include "scenes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ScenePage *page(SceneState *s) { return s->pages + s->active; }

static void event(SceneState *s, SceneCommand cmd, uintptr_t arg) {
    s->call(s->user, cmd, arg, 0, 0);
}

static void sound(SceneState *s, unsigned variant) {
    s->call(s->user, SCENE_SOUND, 4, variant, 0);
}

static void show_page(SceneState *s, int32_t index) {
    event(s, SCENE_ENTER, index);
    s->primary = s->secondary = s->transient = 0;
    page(s)->counter = (uint32_t)-10;
    event(s, SCENE_DISPATCH, 0);
    page(s)->counter = (uint32_t)-10;
    event(s, SCENE_PALETTE, page(s)->palette);
    event(s, SCENE_PRESENT, 0);
}

static void select_track(SceneState *s, int32_t index) {
    SceneItem *item = &page(s)->items[index];
    if (item->sprites && !item->action) {
        event(s, SCENE_RESET, 0);
        SceneItem *old = &page(s)->items[s->selected];
        old->frame = old->initial;
        page(s)->items[index].frame = 2;
        sound(s, 2);
        if (page(s)->background) event(s, SCENE_BACKGROUND, 0);
        event(s, SCENE_OBJECTS, 0);
        event(s, SCENE_PRESENT, 0);
        s->selected = index;
    }
    s->track = (uint32_t)index + 1;
    if (s->playing != s->track) {
        s->playing = s->track;
        s->audio_time = 0;
        event(s, SCENE_MUSIC, s->track);
    }
}

static void save_binary(SceneState *s, const char *path, const void *data, size_t size) {
    uintptr_t f = s->call(s->user, SCENE_OPEN, (uintptr_t)path, (uintptr_t)"wb", 0);
    if (f) {
        s->call(s->user, SCENE_WRITE, (uintptr_t)data, size, f);
        event(s, SCENE_CLOSE, f);
    }
}

static void clear_editor(SceneState *s);

static void save_editor(SceneState *s) {
    char path[64], row[80];
    snprintf(path, sizeof(path), "saves\\track%d.dat", (int32_t)s->file_index);
    uintptr_t f = s->call(s->user, SCENE_OPEN, (uintptr_t)path, (uintptr_t)"wt", 0);
    if (f) {
        for (int32_t i = 0; i < s->count; ++i) {
            int n = snprintf(row, sizeof(row), "%d\n", s->entries[i].piece);
            s->call(s->user, SCENE_WRITE, (uintptr_t)row, n, f);
        }
    }
    event(s, SCENE_CLOSE, f);
    clear_editor(s);
}

static void clear_editor(SceneState *s) {
    for (int32_t i = 0; i < s->count; ++i)
        event(s, SCENE_FREE, s->entries[i].handle);
    memset(s->entries, 0, sizeof(s->entries));
    s->editor_flag = 0;
    for (int32_t i = 0; i < s->variant_count; ++i) s->variants[i] = 0;
    s->count = s->scroll_x = s->scroll_y = 0;
    s->cursor_x = s->origin_x;
    s->cursor_y = s->origin_y;
}

static void record_time(SceneState *s, uint32_t track) {
    s->call(s->user, SCENE_RANK, track, s->seconds, 0);
    save_binary(s, "saves\\times.dat", s->times, sizeof(s->times));
}

static void championship_result(SceneState *s) {
    if (!s->success) {
        for (int32_t i = 0; i < s->result_count; ++i) {
            SceneItem *item = &s->pages[1].items[i];
            item->frame = item->initial;
            s->results[i] = (SceneResult){0,0};
        }
        s->progress = 1;
        return;
    }
    record_time(s, s->progress);
    uint32_t i = s->progress - 1;
    s->results[i] = (SceneResult){s->seconds, 1};
    SceneItem *track = &s->pages[4].items[i];
    if (track->action) {
        track->action = track->initial = track->frame = 0;
        s->available[i] = s->unlocked[i] = 1;
        save_binary(s, "saves\\onoff.dat", s->unlocked, sizeof(s->unlocked));
    }
    ++s->progress;
}

static void race(SceneState *s, int championship) {
    s->championship = championship;
    sound(s, 0);
    event(s, SCENE_RACE, championship ? s->progress : (s->custom ? 0 : s->track));
    if (championship) championship_result(s);
    if (s->running) s->wheel = s->wheel_ids[s->pending];
    if (!championship && s->success)
        record_time(s, s->custom ? s->slot + 8 : s->track);
}

void activate_scene(SceneState *s, int32_t index) {
    uint32_t cmd = page(s)->items[index].command;
    switch (cmd) {
    case 1:
    case 4:
        s->previous = s->active;
        s->active = page(s)->items[index].target;
        s->timer = 0;
        sound(s, cmd == 4);
        if (cmd == 4) save_editor(s);
        break;
    case 2:
        select_track(s, index);
        return;
    case 3:
        s->timer = 0;
        if (s->count) {
            sound(s, 3);
            event(s, SCENE_UNDO, 0);
        }
        return;
    case 5:
        sound(s, 1);
        s->slot = index;
        return;
    case 66:
        sound(s, 1);
        s->active = s->previous;
        break;
    case 67:
        sound(s, 1);
        s->previous = s->active;
        s->active = page(s)->items[index].target;
        break;
    case 100:
    case 101:
        race(s, cmd == 101);
        s->active = page(s)->items[index].target;
        break;
    case 102:
        if (!s->count) return;
        event(s, SCENE_PREPARE, 0);
        save_editor(s);
        s->championship = 0;
        s->previous = s->active;
        s->active = page(s)->items[index].target;
        break;
    case 103:
        s->quit = s->exit_requested = 1;
        s->timer = 0;
        return;
    default:
        return;
    }
    show_page(s, index);
    if (cmd == 102) s->custom = 1;
}

static uint32_t query(SceneState *s, SceneCommand command, uintptr_t arg) {
    return (uint32_t)s->call(s->user, command, arg, 0, 0);
}

static void load_track(SceneState *s) {
    char path[64], row[80];
    s->file_index = s->slot;
    snprintf(path, sizeof(path), "saves\\track%d.dat", (int32_t)s->file_index);
    uintptr_t f = s->call(s->user, SCENE_OPEN, (uintptr_t)path, (uintptr_t)"rt", 0);
    clear_editor(s);
    if (f) {
        while (s->call(s->user, SCENE_READ, (uintptr_t)row, sizeof(row), f))
            event(s, SCENE_APPEND, (uint32_t)strtol(row, NULL, 10));
    }
    event(s, SCENE_CLOSE, f);
}

static uint32_t load_asset(SceneState *s, SceneLoader *l, SceneCommand cmd,
                           const char *file, const char *error) {
    char path[256];
    snprintf(path, sizeof(path), "%s%s", l->directory, file);
    uint32_t id = query(s, cmd, (uintptr_t)path);
    if (error && !id)
        s->call(s->user, SCENE_ERROR, (uintptr_t)"Error", (uintptr_t)error, 0);
    return id;
}

static void load_garage(SceneState *s, SceneLoader *l, int editor) {
    if (editor) event(s, SCENE_SERVICE, 0);
    load_asset(s, l, SCENE_ALF, "garage.alf", NULL);
    if (editor) event(s, SCENE_SERVICE, 0);
    else if (!l->border)
        l->border = load_asset(s, l, SCENE_ASP, "thmnl.asp", "Couldn't Load Border");
    if (!l->lights)
        l->lights = load_asset(s, l, SCENE_ASP, "glight.asp", "Couldn't Load glight");
    if (editor) event(s, SCENE_SERVICE, 0);
    if (!l->pieces) {
        s->variant_count = 16;
        l->pieces = load_asset(s, l, SCENE_ASP, "pieces.asp", NULL);
    }
    if (editor) {
        event(s, SCENE_SERVICE, 0);
        load_track(s);
        event(s, SCENE_SERVICE, 0);
        l->changed = 0;
    } else {
        event(s, SCENE_THUMBNAILS, 0);
        event(s, SCENE_SERVICE, 0);
        event(s, SCENE_REFRESH, 0);
    }
}

static void load_wheel(SceneState *s, SceneLoader *l, int championship) {
    event(s, SCENE_SERVICE, 0);
    event(s, SCENE_WHEEL, s->wheel);
    l->model = l->source_model;
    l->object = l->source_object;
    l->ready = 0;
    float xyz[3] = {(float)l->position[0], (float)l->position[1], (float)l->position[2]};
    s->call(s->user, SCENE_POSITION, l->object, (uintptr_t)xyz, 0);
    s->call(s->user, SCENE_ANGLE, l->object, l->rotation - 80u, l->phase);
    event(s, SCENE_SERVICE, 0);
    if (!l->ready) {
        l->ready = 1;
        event(s, SCENE_INIT, s->active);
        uint32_t a = query(s, SCENE_PARAM_A, l->model);
        uint32_t b = query(s, SCENE_PARAM_B, l->model);
        uint32_t c = query(s, SCENE_PARAM_C, l->model);
        s->call(s->user, SCENE_APPLY, c, b, a);
    }
    s->call(s->user, SCENE_VIEW, s->framebuffer, 640, 480);
    if (championship) {
        if (s->playing != s->progress) {
            s->audio_time = 0;
            event(s, SCENE_MUSIC, s->progress);
        }
        s->playing = s->progress;
    }
    l->started = query(s, SCENE_TICKS, 0);
    if (s->running) l->cue = 1;
}

void enter_scene(SceneState *s, SceneLoader *l) {
    s->timer = l->flag18 = l->flagd0 = l->flag24 = s->custom = 0;
    page(s)->counter = 0;
    event(s, SCENE_RESET, 0);
    l->started = query(s, SCENE_TICKS, 0);
    event(s, SCENE_SERVICE, 0);
    switch (l->kind) {
    case 1: case 2:
        load_garage(s, l, l->kind == 2);
        break;
    case 3:
        l->garage = 1;
        event(s, SCENE_GARAGE, 0);
        break;
    case 0: case 4: case 5:
        if (l->kind != 0) {
            for (int i = 2; i <= 5; i += 3) {
                if (!s->unlocked[i]) continue;
                SceneItem *o = &page(s)->items[i];
                if (l->kind == 4 || o->frame == 3) o->frame = 0;
                if (l->kind == 5) o->initial = o->action = 0;
            }
        }
        if (l->kind != 5) l->started = query(s, SCENE_TICKS, 0);
        break;
    case 6: case 7:
        load_wheel(s, l, l->kind == 6);
        break;
    }
    l->last_tick = query(s, SCENE_TICKS, 0);
}
