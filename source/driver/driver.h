#ifndef STUNT_DRIVER_H
#define STUNT_DRIVER_H
#include <stdint.h>

// Service IDs preserve the original call targets for independent verification.
enum DriverService {
    SPAWN=0x429560, CLEAR_POOL=0x41c590, STOP_AUDIO=0x4162e0,
    OPEN_JAM=0x413298, SETUP_CUSTOM=0x41c450,
    READ_CUSTOM=0x413874, READ_INDEXED=0x41361c, TICK=0x415fcc,
    APPLY_PALETTE=0x416088, PRESENT=0x4180d4, SOUND_SLOT=0x413ac0,
    INPUT=0x42ce2c, PREPARE=0x41bea8, PALETTE_RANGE=0x413f88,
    LOOKUP=0x432020, FADE=0x4328b0, COUNTDOWN=0x42c8dc,
    AUDIO=0x41b7ac, CRASH=0x42c584, FPS=0x413aec, AWARD=0x41ecc0,
    MOTION=0x429fa4, PUMP=0x41a374, END_TRACK=0x418018,
    FREE_FRAME=0x42dce7, CLOSE_JAM=0x413860
};

typedef struct Driver Driver;
typedef int32_t (*DriverCall)(Driver *state, int service, int argument);
struct Driver {
    int32_t crash_counter; // 005f75a0
    int32_t frame; // 005f75c0
    int32_t piece_end; // 005f75d4
    int32_t lane; // 005f74dc
    int32_t paused; // 005f732c
    int32_t engine; // 005f7474
    int32_t y; // 005f7354
    int32_t elapsed; // 005f7304
    int32_t tricks; // 005f74a8
    int32_t crashes; // 005f74a4
    int32_t speed_sum; // 005f749c
    int32_t count; // 005f74a0
    int32_t overtime; // 005f7320
    int32_t finished; // 005f726c
    int32_t wide; // 005f72e4
    int32_t discard; // 005f73d8
    int32_t mode; // 005f760c
    int32_t award_busy; // 005f72c0
    int32_t award; // 005f72bc
    int32_t air_time; // 005f72d8
    int32_t air_active; // 005f72dc
    int32_t clock_ms; // 005f7300
    int32_t jam; // 005f7610
    int32_t width; // 005f7244
    int32_t height; // 005f7248
    int32_t palette_flag; // 005d3c30
    int32_t pieces_seen; // 005f7ad4
    int32_t piece_index; // 005f7ad0
    int32_t end; // 005d3d58
    int32_t start_flag; // 005f7360
    int32_t active_sound; // 005f74c8
    int32_t analog; // 005f74bc
    int32_t roll_first; // 005f74c0
    int32_t axis; // 005f74ac
    int32_t axis_y; // 005f74b0
    int32_t interval; // 005f7328
    int32_t length; // 005fc750
    int32_t seed; // 005f7294
    int32_t parity; // 005f7298
    int32_t crashed; // 005f72ac
    int32_t advance; // 005f75c4
    int32_t light; // 005f7280
    int32_t light_index; // 005f727c
    int32_t frame_units; // 005fc74c
    int32_t gear; // 005f7338
    int32_t speed; // 005f7468
    int32_t demo; // 005f75d8
    int32_t marker; // 005f7590
    int32_t marker_x; // 005f7594
    int32_t marker_y; // 005f7598
    int32_t marker_frame; // 005f759c
    int32_t x; // 005f7350
    int32_t abort; // 005f7268
    int32_t expired; // 005f7264
    int32_t target; // 005f7318
    int32_t points; // 005d3d48
    int32_t result_crashes; // 005d3d4c
    int32_t result_tricks; // 005d3d50
    int32_t seconds; // 005d3d54
    int32_t audio_flag; // 005f74cc
    char name[24];
    char message[32];
    uint8_t palette[144], saved_palette[144]; // Entries 80..127
    int32_t jam_width, jam_height, jam_frames;
    const int32_t *codes; // DAT event word indexed by frame
    const uint8_t *pieces; // Custom track, terminated by bit 7
    DriverCall call;
};

int driver_run(Driver *d);
#endif
