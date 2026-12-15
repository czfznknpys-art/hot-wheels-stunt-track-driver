#include "trackio.h"
#include "../portable/bytes.h"
#include <string.h>

ActionInput action_input = { .notify = update_action };

int game_startup(Startup *s, uintptr_t instance, const StartupServices *host) {
    s->ram_tight = 1;
    s->cd_tight = 1;
    host->change_directory(host->read_setting());
    host->init_models();
    host->set_focal(1000);
    host->allocate_textures(4);
    s->instance = instance;
    if (host->initialize_game()) {
        s->track = 0;
        s->demo = 0;
        s->menu = 0;
        host->game_loop();
    }
    host->release_models();
    host->release_inputs();
    host->shutdown_dsound();
    host->release_display();
    return 1;
}

void toggle_lights(GarageObjects *g, Scene *scene) {
    g->lights_visible = !g->lights_visible;
    g->show_lights = g->lights_visible;
    if (!g->lights_visible) {
        instance_reset(scene, (unsigned)g->light_object[1]);
        instance_reset(scene, (unsigned)g->light_object[0]);
        return;
    }
    for (int i = 0; i < 2; i++) {
        int index = instance_add(scene, (unsigned)g->lights[i], 320, 360, 210, 0);
        g->light_object[i] = index;
        if (index >= 0) {
            Instance *light = &scene->objects[index];
            instance_angles(light, -100, 0, 0);
            instance_shade(light, 1);
            instance_mode(light, 1);
        }
    }
}

void toggle_wall(GarageObjects *g, Scene *scene, const ModelBank *bank, void (*prepare)(void)) {
    g->wall_visible = !g->wall_visible;
    g->show_wall = g->wall_visible;
    if (!g->wall_visible) {
        instance_reset(scene, (unsigned)g->wall_object);
        return;
    }
    g->wall_object = instance_add(scene, (unsigned)g->wall, 320, 160, 300, 1024);
    if (g->wall_object < 0) return;
    Instance *wall = &scene->objects[g->wall_object];
    wall->shared = bank->slots[g->wall].shared != NULL;
    instance_group(wall, 1);
    wall->order = 1;
    prepare();
    g->wall_ready = 1;
}

enum { EFFECT_SLOTS = 16, SPARK_WORDS = 4, TRAIL_WORDS = 5, OPAQUE = 15 };
enum { POS_X, POS_Y, LIFE, SIDE, MIRROR };

/* The original SAR floors negative coordinates, unlike signed C division. */
static int32_t pixel_position(int32_t fixed) {
    return fixed / 256 - (fixed % 256 < 0);
}

static int32_t add32(int32_t a, int32_t b) {
    return stunt_signed32((uint32_t)a + (uint32_t)b);
}

static int32_t subtract32(int32_t a, int32_t b) {
    return stunt_signed32((uint32_t)a - (uint32_t)b);
}

void draw_trails(Race *race, const Effects *fx) {
    for (int i = 0; i < EFFECT_SLOTS; i++) {
        int32_t *trail = &race->trails[TRAIL_WORDS * i];
        if (!trail[LIFE]) continue;
        int frame = 15 - trail[LIFE] / 2;
        if (trail[LIFE] == 24) fx->sound(2);
        if (frame < 0) frame = 0;
        int32_t dx = fx->horizontal[frame];
        int32_t dy = add32(fx->vertical[frame], 46);
        if (trail[MIRROR]) dx = subtract32(0, dx);
        else if (frame < 5) frame -= 5;
        if (race->inhibit4) {
            dy /= 2;
            dx = stunt_signed32((uint32_t)dx * 3u) / 4;
        }
        fx->draw(fx->trails, frame + 8, subtract32(trail[POS_X], dx),
                 subtract32(trail[POS_Y], dy), OPAQUE);
        if (race->combo4 && !trail[MIRROR]) {
            int flash = 32 + ((15u - (uint32_t)trail[LIFE]) & 15u);
            fx->draw(fx->trails, flash, pixel_position(race->lateral), add32(fx->car_y, 30), OPAQUE);
        }
        trail[LIFE]--;
    }
}

void draw_sparks(Race *race, const Effects *fx) {
    for (int i = 0; i < EFFECT_SLOTS; i++) {
        int32_t *spark = &race->sparks[SPARK_WORDS * i];
        if (!spark[LIFE]) continue;
        int frame = 24 - spark[LIFE];
        if (frame < 16) frame = 16;
        int alternate = (race->seed ^ i) & 1;
        frame += spark[SIDE] ? 8 + 8 * alternate : -8 * alternate;
        fx->draw(fx->sparks, frame, spark[POS_X], spark[POS_Y], OPAQUE);
        spark[LIFE]--;
        spark[POS_Y] = add32(spark[POS_Y], 22 - spark[LIFE] + pixel_position(race->display_speed));
        int drift = 28 - spark[LIFE];
        spark[POS_X] = add32(spark[POS_X], spark[SIDE] ? drift : -drift);
    }
}

void advance_animation(Animation *anim, const Effects *fx) {
    if (anim->age) {
        anim->frame = add32(anim->frame, 1);
        fx->draw(fx->sparks, anim->frame, pixel_position(anim->x), pixel_position(anim->y), OPAQUE);
        anim->age = add32(anim->age, 1);
        if (anim->age > 16) anim->age = 0;
    }
}

int take_key_press(Devices *devices, unsigned key) {
    if (!devices->latch[key] || !devices->level[key]) return 0;
    devices->latch[key] = 0;
    return 1;
}

void clear_actions(void) {
    memset(action_input.actions, 0, sizeof action_input.actions);
    memset(action_input.mapping, 0, sizeof action_input.mapping);
}

static void transition(KeyAction *a, int pressed, uint32_t stamp) {
    a->changed = 1;
    if (pressed) a->released_ms = stamp - a->stamp;
    else a->held_ms = stamp - a->stamp;
    a->stamp = stamp;
}

static int change_action(uint32_t action, int pressed, uint32_t stamp) {
    KeyAction *a = &action_input.actions[action];
    if (pressed) {
        a->held = add32(a->held, 1);
        if (a->held != 1) return 0;
    } else if ((a->held = subtract32(a->held, 1)) != 0) {
        if (a->held < 0) a->held = 0;
        return 0;
    }
    transition(a, pressed, stamp);
    return 1;
}

void update_action(uint32_t key) {
    Devices *d = action_input.devices;
    change_action(action_input.mapping[key], d->level[key] != 0, d->stamp[key]);
}

void assign_action(uint32_t key, uint32_t action) {
    if (action_input.mapping[key] == action) return;
    remove_action(key);
    action_input.mapping[key] = action;
    KeyAction *a = &action_input.actions[action];
    if (action_input.devices->level[key]) {
        a->held = add32(a->held, 1);
        if (a->held == 1) transition(a, 1, action_input.ticks());
    }
    bind_key(action_input.devices, key, &action_input.notify);
}

void remove_action(uint32_t key) {
    uint32_t previous = action_input.mapping[key];
    if (!previous) return;
    KeyAction *a = &action_input.actions[previous];
    if (action_input.devices->level[key]) {
        a->held = subtract32(a->held, 1);
        if (a->held == 0) transition(a, 0, action_input.ticks());
    }
    action_input.mapping[key] = 0;
    bind_key(action_input.devices, key, NULL);
}

void assign_actions(int count, const KeyBinding *bindings) {
    for (int i = 0; i < count; i++)
        assign_action(bindings[i].key, bindings[i].action);
}

void remove_actions(int count, const KeyBinding *bindings) {
    for (int i = 0; i < count; i++)
        remove_action(bindings[i].key);
}

void unbind_actions(void) {
    for (unsigned key = 0; key < DEVICE_KEYS; key++) remove_action(key);
}

void apply_action(uint32_t action, int pressed, uint32_t stamp) {
    change_action(action, pressed, stamp);
}

void record_action(uint32_t key) {
    Devices *d = action_input.devices;
    unsigned action = action_input.mapping[key];
    int pressed = d->level[key] != 0;
    uint32_t stamp = d->stamp[key];
    if (change_action(action, pressed, stamp) && action_input.next) {
        *action_input.next++ = (KeyChange){action, (uint32_t)pressed, stamp - action_input.recorded_at};
        action_input.recorded_at = stamp;
        if (action_input.next == action_input.limit) action_input.next = NULL;
    }
}

void start_action_log(KeyChange *log, int count) {
    if (count > 0) {
        action_input.first = log;
        action_input.next = log;
        action_input.limit = log + count;
        action_input.recorded_at = action_input.ticks();
        action_input.notify = record_action;
    }
}

void stop_action_log(int *count) {
    action_input.notify = update_action;
    if (count) {
        KeyChange *end = action_input.next ? action_input.next : action_input.limit;
        *count = end ? (int)(end - action_input.first) : 0;
    }
}
