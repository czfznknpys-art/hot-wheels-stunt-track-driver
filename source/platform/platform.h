#ifndef STUNT_PLATFORM_H
#define STUNT_PLATFORM_H
#include "../devices/devices.h"

typedef struct {
    uint32_t window, message, wparam, lparam, time;
    int32_t x, y;
} PlatformMessage;
typedef struct {
    uint32_t instance, window, exiting, timer, active, interval, initialized;
    uint32_t running, sampled, frames, quit, status, force_feedback;
    uint8_t pad_info[580];
    uint8_t scratch[5120];
} Platform;
typedef struct {
    uint32_t (*ticks)(void);
    void (*wait)(void);
    int (*peek)(PlatformMessage *);
    void (*translate)(const PlatformMessage *);
    void (*dispatch)(const PlatformMessage *);
    uint32_t (*default_proc)(const PlatformMessage *);
    void (*reacquire)(void);
    uint32_t (*set_timer)(uint32_t window, uint32_t id, uint32_t interval);
    void (*update)(uint32_t);
    void (*focus)(uint32_t);
    void (*kill_timer)(uint32_t, uint32_t);
    void (*destroy)(uint32_t);
} PlatformHost;

uint32_t game_instance(const Platform *);
uint32_t game_window(const Platform *);
void start_window_timer(Platform *, const PlatformHost *);
void destroy_window(Platform *, const PlatformHost *);
uint32_t window_proc(Platform *, const PlatformHost *, const PlatformMessage *);
int pump_messages(Platform *, const PlatformHost *);
void wait_and_pump_messages(Platform *, const PlatformHost *);
uint32_t pump_status(Platform *, const PlatformHost *);
void platform_bind(Platform *, const PlatformHost *);
int platform_pump(void);
uint32_t platform_ticks(void);

typedef struct {
    int32_t (*create_input)(uint32_t instance, uint32_t version, uintptr_t *input);
    int32_t (*create_device)(uintptr_t input, enum DeviceId, const uint8_t *guid, uintptr_t *base);
    int32_t (*query_device)(uintptr_t base, uintptr_t *device);
    int32_t (*format)(uintptr_t, enum DeviceId);
    int32_t (*cooperative)(uintptr_t, uint32_t window, uint32_t flags);
    uintptr_t (*event)(void);
    int32_t (*notify)(uintptr_t, uintptr_t event);
    int32_t (*buffer)(uintptr_t, uint32_t size);
    int32_t (*acquire)(uintptr_t);
    int32_t (*first_pad)(uintptr_t input, const uint8_t **info);
    int32_t (*capabilities)(uintptr_t, uint32_t *flags);
    SetPadProperty set_property;
} InputSetup;
int init_dinput(Platform *, Devices *, DeviceHandles *, const InputSetup *);
typedef struct {
    uint32_t (*icon)(uint32_t);
    uint32_t (*cursor)(uint32_t);
    uint32_t (*brush)(uint32_t);
    void (*register_class)(uint32_t style, uint32_t instance, uint32_t icon, uint32_t cursor, uint32_t brush, const char *name);
    uint32_t (*metric)(uint32_t);
    uint32_t (*create)(const char *name, const char *title, uint32_t style, uint32_t width, uint32_t height, uint32_t instance);
    void (*failure)(int fullscreen);
} WindowSetup;
int create_main_window(Platform *, const PlatformHost *, const WindowSetup *, int fullscreen);
#endif
