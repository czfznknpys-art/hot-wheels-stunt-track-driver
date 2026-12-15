#ifndef STUNT_TRACKIO_H
#define STUNT_TRACKIO_H

#include "../devices/devices.h"
#include "../models/models.h"
#include "../race/race.h"

enum { ACTION_COUNT = 256 };

typedef struct {
    int32_t held;
    uint32_t changed, stamp, held_ms, released_ms;
} KeyAction;

typedef struct {
    uint32_t key, action;
} KeyBinding;

typedef struct {
    uint32_t action, pressed, delay;
} KeyChange;

/* All bound device callbacks consult the same, replaceable notify slot. */
typedef struct {
    Devices *devices;
    DeviceClock ticks;
    DeviceNotify notify;
    uint32_t mapping[DEVICE_KEYS];
    KeyAction actions[ACTION_COUNT];
    KeyChange *first, *next, *limit;
    uint32_t recorded_at;
} ActionInput;

extern ActionInput action_input;
int take_key_press(Devices *devices, unsigned key);
void clear_actions(void);
void update_action(uint32_t key);
void assign_action(uint32_t key, uint32_t action);
void remove_action(uint32_t key);
void assign_actions(int count, const KeyBinding *bindings);
void remove_actions(int count, const KeyBinding *bindings);
void unbind_actions(void);
void apply_action(uint32_t action, int pressed, uint32_t stamp);
void record_action(uint32_t key);
void start_action_log(KeyChange *log, int count);
void stop_action_log(int *count);

typedef struct {
    int32_t x, y, frame, age;
} Animation;

typedef struct {
    const int32_t *horizontal, *vertical;
    void (*draw)(unsigned sprite, int frame, int x, int y, int opacity);
    void (*sound)(int);
    unsigned sparks, trails;
    int32_t car_y;
} Effects;

void draw_trails(Race *, const Effects *);
void draw_sparks(Race *, const Effects *);
void advance_animation(Animation *, const Effects *);

typedef struct {
    int32_t lights[2], light_object[2], wall, wall_object;
    int32_t lights_visible, wall_visible, show_lights, show_wall, wall_ready;
} GarageObjects;
void toggle_lights(GarageObjects *, Scene *);
void toggle_wall(GarageObjects *, Scene *, const ModelBank *, void (*prepare)(void));

typedef struct {
    int32_t ram_tight, cd_tight, track, demo, menu;
    uintptr_t instance;
} Startup;

typedef struct {
    const char *(*read_setting)(void);
    void (*change_directory)(const char *);
    void (*init_models)(void);
    void (*set_focal)(int);
    void (*allocate_textures)(int);
    int (*initialize_game)(void);
    void (*game_loop)(void);
    void (*release_models)(void);
    void (*release_inputs)(void);
    void (*shutdown_dsound)(void);
    void (*release_display)(void);
} StartupServices;
int game_startup(Startup *, uintptr_t instance, const StartupServices *);
#endif
