#ifndef STUNT_DEVICES_H
#define STUNT_DEVICES_H
#include <stdint.h>

enum { DEVICE_KEYS=295, MOUSE_FIRST=256, PAD_UP=259, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_FIRST };
typedef struct { uint32_t offset, data, time, sequence; } DeviceEvent;
typedef struct { int32_t x, y; uint32_t unused[10]; uint8_t buttons[32]; } PadSample;
typedef struct { uint32_t mouse; int32_t x, y; uint32_t delay; } Motion;
typedef uint32_t (*DeviceClock)(void);
typedef void (*DeviceNotify)(uint32_t key);
typedef struct {
    uint32_t level[DEVICE_KEYS], latch[DEVICE_KEYS], stamp[DEVICE_KEYS];
    int32_t dx, dy;
    uint32_t enabled, buttons;
    int32_t x, y, left, right, up, down;
    uint32_t queue[32], write, read, last_tick, repeat, countdown, buffering;
    uint32_t delay, period;
    Motion *record, *next, *limit;
    uint32_t recorded_at;
    int32_t last_x, last_y;
    uint32_t log_mouse, log_pad;
    const Motion *play, *current, *end;
    uint32_t due;
    DeviceNotify *notify[DEVICE_KEYS];
} Devices;

/* A device read returns its HRESULT. The host supplies up to 32 records. */
enum DeviceId { KEYBOARD, MOUSE, PAD };
typedef struct {
    DeviceClock ticks;
    int (*ready)(enum DeviceId);
    int32_t (*read)(enum DeviceId, DeviceEvent *, uint32_t *);
    int32_t (*acquire)(enum DeviceId);
    int32_t (*poll_pad)(void);
    int32_t (*sample)(PadSample *);
} DeviceHost;

typedef struct {
    uintptr_t keyboard, mouse, pad, extra, input, mouse_event, key_event;
    void (*unacquire)(uintptr_t);
    void (*release)(uintptr_t);
    void (*close_event)(uintptr_t);
} DeviceHandles;
int acquire_devices(Devices *, const DeviceHost *, DeviceHandles *);
void release_devices(Devices *, DeviceHandles *);
int poll_devices(Devices *, const DeviceHost *);
void buffer_keys(Devices *, uint32_t);
void repeat_timing(Devices *, uint32_t, uint32_t);
uint32_t pop_key(Devices *);
void bind_key(Devices *, uint32_t, DeviceNotify *);
void cursor_visible(int visible, int (*show)(int));
void pad_position(const Devices *, int32_t *, int32_t *);
void pad_buttons(Devices *, uint32_t);
void pad_enable(Devices *, int, int);
void start_recording(Devices *, Motion *, int32_t, uint32_t, uint32_t, DeviceClock);
uint32_t stop_recording(Devices *);
void start_playback(Devices *, const Motion *, int32_t, DeviceClock);
uint32_t stop_playback(Devices *);
void poll_playback(Devices *, DeviceClock);
int first_device_guid(const uint8_t *, uint8_t *);
typedef struct { int32_t low, high; double dead_zone, saturation, threshold; } PadAxis;
typedef struct { uint32_t size, header, offset, how; int32_t value, high; } PadProperty;
typedef int32_t (*SetPadProperty)(uint32_t, const PadProperty *);
int calibrate_pad(Devices *, int, const PadAxis axes[2], uint32_t, SetPadProperty);
#endif
