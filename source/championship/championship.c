#include "championship.h"

_Static_assert(sizeof(WheelSlot) == 20, "wheel.dat record size");

/* 0041ecc0. A request does not yet enable the vehicle. */
int request_wheel(WheelRewards *r, uint32_t slot) {
    if (r->slots[slot].enabled) return 0;
    r->pending = (int32_t)slot;
    r->running = 1;
    return 1;
}

static void save_wheels(const WheelRewards *r, const RewardServices *io) {
    uintptr_t stream = io->call(io->context, REWARD_OPEN,
                                (uintptr_t)"saves\\wheel.dat", (uintptr_t)"wb", 0);
    if (stream) {
        // wheel.dat stores five little-endian dwords per car.
        uint8_t data[sizeof r->slots];
        unsigned pos = 0;
        for (unsigned i = 0; i < sizeof r->slots / sizeof r->slots[0]; ++i) {
            const WheelSlot *slot = &r->slots[i];
            const uint32_t fields[] = {(uint32_t)slot->x, (uint32_t)slot->y,
                                       slot->enabled, slot->frame, slot->model};
            for (unsigned j = 0; j < 5; ++j)
                for (unsigned shift = 0; shift < 32; shift += 8)
                    data[pos++] = (uint8_t)(fields[j] >> shift);
        }
        io->call(io->context, REWARD_WRITE, (uintptr_t)data, sizeof data, stream);
        io->call(io->context, REWARD_CLOSE, stream, 0, 0);
    }
}

/* 0041ecf4 writes the still-locked table on a new request. */
void toggle_wheel(WheelRewards *r, uint32_t slot, const RewardServices *io) {
    if (request_wheel(r, slot)) save_wheels(r, io);
    else r->slots[slot].enabled = 0;
}

void finish_reward(WheelRewards *r, const RewardServices *io) {
    io->call(io->context, REWARD_RELEASE, r->effect, 0, 0);
    r->effect = r->busy = 0;
    r->slots[r->pending].enabled = 1;
    save_wheels(r, io);
    r->pending = -1;
    r->running = 0;
}

void update_reward(WheelRewards *r, const RewardServices *io) {
    uint32_t deadline = r->started + r->duration;
    if ((uint32_t)io->call(io->context, REWARD_CLOCK, 0, 0, 0) >= deadline) {
        finish_reward(r, io);
        return;
    }
    if (r->cue) {
        io->call(io->context, REWARD_SOUND, 5, 0, 0);
        r->cue = 0;
    }
    deadline = r->started + r->duration;
    if ((uint32_t)io->call(io->context, REWARD_CLOCK, 0, 0, 0) + 2500u < deadline)
        io->call(io->context, REWARD_EARLY, 0, 0, 0);
    io->call(io->context, REWARD_A, 0, 0, 0);
    io->call(io->context, REWARD_B, 0, 0, 0);
}

void stunt_marker(WheelRewards *r) {
    static const uint8_t slots[] = {0,2,6,3,7,10,4,9,0,11,5,1,8,0};
    if (r->demo || !r->award) return;
    r->award_busy = request_wheel(r, slots[r->award]);
    if (r->award_busy) {
        r->marker_x = r->x;
        r->marker_y = r->y;
        r->marker_frame = r->award * 8 + 8;
        r->marker = 1;
    }
    r->award = 0;
}

/* The following functions are projections of larger routines. */
void race_reward(WheelRewards *r, uint32_t timed, uint32_t success, uint32_t slot) {
    if (timed && success) request_wheel(r, slot);
}

void stunt_reward(WheelRewards *r, uint32_t custom, uint32_t timed, uint32_t rolls,
                  int32_t points, uint32_t flips, uint32_t spins) {
    if (custom || timed || r->award_busy) return;
    if (rolls) r->award = 11;
    if (points > 12) r->award = 5;
    if (flips && spins) r->award = 3;
}

void two_wheel_reward(WheelRewards *r, uint32_t timed, int32_t wheel_timer) {
    if (!timed && !r->award_busy && wheel_timer > 4) r->award = 7;
}

/* 004249fa..00424b3f. Ranking and file services are separate in scenes.c.
   Return 1 if the original would write the onoff.dat array. */
int championship_result_state(Championship *p, uint32_t success, uint32_t seconds) {
    if (!success) {
        for (unsigned i = 0; i < 6; ++i) {
            p->frame[i] = p->initial[i];
            p->seconds[i] = p->recorded[i] = 0;
        }
        p->stage = 1;
        return 0;
    }
    unsigned i = p->stage - 1;
    p->seconds[i] = seconds;
    p->recorded[i] = 1;
    int changed = p->locked[i] != 0;
    if (changed) {
        p->locked[i] = p->choice_initial[i] = p->choice_frame[i] = 0;
        p->available[i] = p->unlocked[i] = 1;
    }
    ++p->stage;
    return changed;
}

int championship_won(uint32_t stage) {
    return stage > 6;
}

/* Page 4, object 6. Its rectangle is center-based with open edges.
   Assumes the original page and no earlier object intercepting the cursor. */
int wire_selected(float x, float y, uint32_t secondary, uint32_t base_enabled, uint32_t pending) {
    return !pending && x > 230 && x < 310 && y > 65 && y < 135 && secondary && base_enabled;
}
