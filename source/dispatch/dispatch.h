#ifndef HW_DISPATCH_H
#define HW_DISPATCH_H
#include <stdint.h>

typedef struct {
    const uint32_t *frames;
    int32_t x, y, initial, current;
} DispatchObject;

typedef struct {
    uint32_t background, kind, width, height;
    DispatchObject *objects;
    int32_t count;
    uint32_t palette, duration, counter;
} MenuScene;

typedef struct {
    int32_t x, y, enabled, frame, reserved;
} DispatchWheel;

typedef struct {
    uint32_t first, second;
} MenuAnimation;

/* Commands run synchronously. Resource handles are host-defined 32-bit IDs.
   The host can change menu state (including the active scene) during a call. */
typedef enum {
    MENU_BACKGROUND, MENU_OBJECTS, MENU_FINISH_MENU, MENU_CONGRATS, MENU_GARAGE, MENU_EDITOR, MENU_CAR_SELECT,
    MENU_CHOICES, MENU_HIT_TEST, MENU_HIGHLIGHT, MENU_SOUND, MENU_SELECT_ITEM, MENU_SPRITE,
    MENU_WHEEL_STEP, MENU_CLOCK_MS, MENU_EARLY_EFFECT, MENU_EFFECT_A, MENU_EFFECT_B, MENU_RELEASE_EFFECT,
    MENU_OPEN_WHEELS, MENU_WRITE_WHEELS, MENU_CLOSE_WHEELS, MENU_WHEEL_END,
    MENU_CLEAR_BUFFER, MENU_BLACK_PALETTE, MENU_PRESENT, MENU_PLAY_VIDEO, MENU_SOUNDTRACK,
    MENU_AUDIO_TIME, MENU_SET_PALETTE, MENU_RESUME_AUDIO, MENU_UPDATE_AUDIO
} MenuCommand;
typedef uintptr_t (*MenuCall)(void *user, MenuCommand cmd,
                              uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d);

typedef struct {
    MenuScene *scenes;
    DispatchWheel *wheels;
    MenuAnimation *animations;
    const uint32_t *icons, *wheel_frames;
    const char *video_dir;
    void *user;
    MenuCall call;
    uint32_t active, framebuffer, blocked, pressed, selected;
    int32_t wheel_count, pending;
    uint32_t wheel_bytes, start, running, cue, effect, busy;
    int32_t progress, animation_count;
    uint32_t audio_a, audio_b, audio_time, reset_two, reset_five, track, playing;
} DispatchMenu;

void dispatch_frame(DispatchMenu *menu);
#endif
