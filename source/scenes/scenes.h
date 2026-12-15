#ifndef HW_SCENES_H
#define HW_SCENES_H
#include <stdint.h>

typedef struct {
    uint32_t sprites, initial, frame, command, target, action;
} SceneItem;

typedef struct {
    SceneItem *items;
    uint32_t background, width, height, palette, counter;
} ScenePage;

typedef struct {
    uint32_t handle, x, y;
    int32_t piece;
} TrackEntry;

typedef struct {
    uint32_t seconds, active;
} SceneResult;

typedef enum {
    SCENE_SOUND, SCENE_ENTER, SCENE_DISPATCH, SCENE_PALETTE, SCENE_PRESENT,
    SCENE_RESET, SCENE_BACKGROUND, SCENE_OBJECTS, SCENE_MUSIC, SCENE_UNDO,
    SCENE_PREPARE, SCENE_RACE, SCENE_RANK, SCENE_OPEN, SCENE_WRITE,
    SCENE_CLOSE, SCENE_FREE, SCENE_TICKS, SCENE_SERVICE, SCENE_ALF,
    SCENE_ASP, SCENE_ERROR, SCENE_THUMBNAILS, SCENE_REFRESH, SCENE_GARAGE,
    SCENE_WHEEL, SCENE_POSITION, SCENE_ANGLE, SCENE_INIT, SCENE_PARAM_A,
    SCENE_PARAM_B, SCENE_PARAM_C, SCENE_APPLY, SCENE_VIEW, SCENE_READ, SCENE_APPEND
} SceneCommand;

typedef uintptr_t (*SceneCall)(void *, SceneCommand, uintptr_t, uintptr_t, uintptr_t);

typedef struct {
    void *user;
    SceneCall call;
    ScenePage *pages;
    SceneResult *results;
    const uint32_t *wheel_ids;
    uint32_t *variants;
    uint32_t active, previous, timer, transient, primary, secondary, selected,
             track, playing, audio_time, slot, championship, custom, success,
             seconds, progress, running, pending, wheel, quit, exit_requested,
             file_index, editor_flag, scroll_x, scroll_y, cursor_x, cursor_y,
             origin_x, origin_y, framebuffer;
    int32_t count, variant_count, result_count;
    uint32_t available[7], unlocked[7];
    uint8_t times[480];
    TrackEntry entries[256];
} SceneState;

void activate_scene(SceneState *s, int32_t index);
typedef struct {
    const char *directory;
    uint32_t kind, started, last_tick, flag18, flagd0, flag24, border, lights, pieces;
    uint32_t changed, garage, cue, ready, model, object, source_model, source_object;
    uint32_t rotation, phase;
    int32_t position[3];
} SceneLoader;
void enter_scene(SceneState *s, SceneLoader *loader);
#endif
