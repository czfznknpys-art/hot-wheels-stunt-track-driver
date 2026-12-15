#ifndef HW_CHAMPIONSHIP_H
#define HW_CHAMPIONSHIP_H
#include <stdint.h>

typedef struct {
    int32_t x, y;
    uint32_t enabled, frame, model;
} WheelSlot;

typedef struct {
    int32_t pending;
    uint32_t running, effect, busy, cue, started, duration;
    uint32_t demo, award, award_busy, x, y, marker, marker_x, marker_y, marker_frame;
    WheelSlot slots[12];
} WheelRewards;

typedef enum {
    REWARD_CLOCK, REWARD_SOUND, REWARD_EARLY, REWARD_A, REWARD_B, REWARD_RELEASE,
    REWARD_OPEN, REWARD_WRITE, REWARD_CLOSE
} RewardEvent;

typedef uintptr_t (*RewardCall)(void *, RewardEvent, uintptr_t, uintptr_t, uintptr_t);

typedef struct {
    void *context;
    RewardCall call;
} RewardServices;

typedef struct {
    uint32_t stage, seconds[6], recorded[6], initial[6], frame[6];
    uint32_t locked[6], choice_initial[6], choice_frame[6], available[6], unlocked[7];
} Championship;

int request_wheel(WheelRewards *, uint32_t slot);
void toggle_wheel(WheelRewards *, uint32_t slot, const RewardServices *);
void finish_reward(WheelRewards *, const RewardServices *);
void update_reward(WheelRewards *, const RewardServices *);
void stunt_marker(WheelRewards *);
void race_reward(WheelRewards *, uint32_t timed, uint32_t success, uint32_t slot);
void stunt_reward(WheelRewards *, uint32_t custom, uint32_t timed, uint32_t rolls,
                  int32_t points, uint32_t flips, uint32_t spins);
void two_wheel_reward(WheelRewards *, uint32_t timed, int32_t wheel_timer);
int championship_result_state(Championship *, uint32_t success, uint32_t seconds);
int championship_won(uint32_t stage);
int wire_selected(float x, float y, uint32_t secondary, uint32_t base_enabled, uint32_t pending);
#endif
