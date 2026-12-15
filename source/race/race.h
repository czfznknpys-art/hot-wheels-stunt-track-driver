#ifndef STUNT_RACE_H
#define STUNT_RACE_H
#include <stdint.h>

// Addresses refer to STUNT.EXE globals, not offsets in this portable struct.
typedef struct {
    int32_t time_points; // 005d3d48
    int32_t result_crashes; // 005d3d4c
    int32_t result_tricks; // 005d3d50
    int32_t seconds; // 005d3d54
    int32_t combo9; // 005f7228
    int32_t combo4; // 005f722c
    int32_t finished; // 005f726c
    int32_t seed; // 005f7294
    int32_t crashed; // 005f72ac
    int32_t jump_fault; // 005f72b4
    int32_t missed; // 005f72b8
    int32_t award; // 005f72bc
    int32_t award_busy; // 005f72c0
    int32_t reason; // 005f72cc
    int32_t crash_frame; // 005f72d0
    int32_t air_frames; // 005f72d4
    int32_t air_time; // 005f72d8
    int32_t air_active; // 005f72dc
    int32_t wide; // 005f72e4
    int32_t two_wheel; // 005f72e8
    int32_t wheel_timer; // 005f72ec
    int32_t skid_ms; // 005f72f4
    int32_t steer_ms; // 005f72f8
    int32_t clock_ms; // 005f7300
    int32_t elapsed_ms; // 005f7304
    int32_t target_ms; // 005f7318
    int32_t remaining; // 005f731c
    int32_t last_dir; // 005f7330
    int32_t keys; // 005f733c
    int32_t backwards; // 005f7340
    int32_t yaw; // 005f7344
    int32_t effective_yaw; // 005f7348
    int32_t lateral; // 005f7350
    int32_t y; // 005f7354
    int32_t clearance; // 005f7358
    int32_t speed; // 005f7364
    int32_t width; // 005f7368
    int32_t speed_band; // 005f736c
    int32_t sample_yaw; // 005f7388
    int32_t prev_yaw; // 005f738c
    int32_t sample_pitch; // 005f7390
    int32_t prev_pitch; // 005f7394
    int32_t sample_roll; // 005f7398
    int32_t prev_roll; // 005f739c
    int32_t accel; // 005f73a0
    int32_t max_rate; // 005f73a4
    int32_t pitch_step; // 005f73a8
    int32_t roll_step; // 005f73ac
    int32_t top; // 005f73b4
    int32_t half_drag; // 005f73bc
    int32_t spin[4]; // 005f73dc
    int32_t flip[4]; // 005f73ec
    int32_t barrel[4]; // 005f73fc
    int32_t points; // 005f740c
    int32_t spins; // 005f7410
    int32_t rolls; // 005f7414
    int32_t flips; // 005f7418
    int32_t pitch; // 005f7428
    int32_t rate; // 005f742c
    int32_t pitch_drift; // 005f7430
    int32_t roll; // 005f7434
    int32_t roll_drift; // 005f7438
    int32_t drift; // 005f743c
    int32_t impact[6]; // 005f7440
    int32_t flag_7458; // 005f7458
    int32_t display_speed; // 005f7468
    int32_t inhibit4; // 005f7478
    int32_t jump_state; // 005f7480
    int32_t crashes; // 005f74a4
    int32_t tricks; // 005f74a8
    int32_t axis; // 005f74ac
    int32_t analog; // 005f74bc
    int32_t lane; // 005f74dc
    int32_t frame; // 005f75c0
    int32_t combo; // 005f75e4
    int32_t timed; // 005f7608
    int32_t mode; // 005f760c
    int32_t end; // 005d3d58
    int32_t reset_flag; // 005f7230
    int32_t history[3]; // 005f7234
    int32_t history_seed; // 005f7240
    int32_t parity; // 005f7298
    int32_t motion; // 005f735c
    int32_t start_flag; // 005f7360
    int32_t bias_enabled; // 005f7370
    int32_t bias; // 005f7374
    int32_t limit; // 005f737c
    int32_t ramp_scale; // 005f73c4
    int32_t pitch_target; // 005f745c
    int32_t roll_target; // 005f7460
    int32_t screen_y; // 005f7464
    int32_t left; // 005f7494
    int32_t right; // 005f7498
    int32_t active_sound; // 005f74c8
    int32_t advance; // 005f75c4
    int32_t curve; // 005f75d0
    int32_t engine_slot; // 005f72f0
    int32_t engine_pitch; // 005f7470
    int32_t engine_enabled; // 005f7474
    int32_t key_edge; // 005fb6ec
    int32_t key_held; // 005fb250
    int32_t crash_edge; // 005fb6c0
    int32_t crash_held; // 005fb224
    int32_t crash_counter; // 005f75a0
    int32_t car_type; // 005f73b8
    int32_t gear; // 005f7338
    int32_t thrust; // 005f73b0
    int32_t brake_ms; // 005f72fc
    int32_t coast_low; // 005f73c8
    int32_t coast_high; // 005f73cc
    int32_t inner_left; // 005f748c
    int32_t inner_right; // 005f7490
    int32_t outer_left; // 005f7484
    int32_t outer_right; // 005f7488
    int32_t interval; // 005f7328
    int32_t slow_mode; // 005f75b8
    int32_t overtime; // 005f7320
    int32_t expired; // 005f7264
    int32_t countdown; // 005f75dc
    int32_t grace; // 005f75e0
    int32_t trail_y; // 005f7378
    int32_t sparks[64]; // 005f6fe8
    int32_t trails[80]; // 005f70e8
    int32_t wall_code; // 005f72c4
    int32_t mean_curve; // 005f72c8
    int32_t turn_factor; // 005f7334
    int32_t turn_assist; // 005f73c0
    int32_t roll_first; // 005f74c0
    int32_t extreme_yaw; // 005f751c
    int32_t axis_y; // 005f74b0
    int32_t turn_distance; // 005f74c4
    int32_t demo; // 005f75d8
    int32_t pad[8]; // 005fb578
    int32_t keypad[11]; // 005fb288
    int32_t arrows[9]; // 005fb48c
    int32_t action_a; // 005fb4b8
    int32_t action_b; // 005fb1e0
    int32_t action_c; // 005fb214
    int32_t action_d; // 005fb24c
    int32_t action_e; // 005fb4b0
    int32_t buttons[2]; // 005fb56c
    int32_t delta_x; // 005fc410
    int32_t delta_y; // 005fc414
    int32_t reset_73d8; // 005f73d8
    int32_t stat_a; // 005f749c
    int32_t stat_b; // 005f74a0
    char track_name[24]; // 005f7614
    char message[32]; // 005f79cc

    // Track record at 005d3d68 + 48 * frame, followed by next event.
    int32_t track_curve, track_left, track_right, reserved, ramp, ground;
    int32_t code, track_pitch, track_roll, next_code, sound_result;
    int32_t ahead[3]; // Track curves 2, 4 and 6 records ahead
    int32_t ticks; // injected tick_ms value for crash initialization
    void (*event)(int kind, int id);
} Race;
enum { RACE_SOUND=1, RACE_EFFECT, RACE_STOP, RACE_SERVICE, RACE_AUDIO,
       RACE_ENGINE=8, RACE_CHANNEL, RACE_FREQUENCY };
void race_control(Race *);
void race_start(Race *);
void race_skid_sound(Race *);
void race_steer_sound(Race *);
uint32_t race_swap_axes(uint32_t keys);
int race_buttons(Race *);
void race_input(Race *);
void race_orient(Race *);
void race_contact(Race *);
void race_clear_effects(Race *);
void race_spark(Race *, int x, int y, int side);
void race_trail(Race *, int x, int y, int side);
int race_sound(Race *, int id);
void race_engine(Race *);
void race_spawn(Race *);
void race_track_event(Race *);
void race_motion(Race *);
void race_impact(Race *);
void race_impact_frame(Race *);
void race_results(Race *);
void race_adjust_speed(Race *, int delta);
void race_speed_band(Race *);
void race_pitch(Race *);
void race_roll(Race *);
void race_damp(Race *);
void race_set_flag(Race *);
void race_reset(Race *);
void race_add(Race *, int points);
void race_sample(Race *);
void race_score(Race *);
void race_center(Race *, int step);
void race_axis(Race *);
void race_keys(Race *);
void race_steer(Race *);
void race_crash(Race *, int reason);
void race_land(Race *);
#endif
