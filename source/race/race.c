#include "race.h"
#include <stdlib.h>
#include <string.h>

static int clamp(int x, int low, int high) {
    return x < low ? low : x > high ? high : x;
}

static void emit(Race *s, int kind, int id) {
    if (s->event) s->event(kind, id);
}

// Keep the low 32 bits of x86 arithmetic without signed C overflow.
static int32_t word32(int64_t x) {
    uint32_t low = (uint32_t)x;
    return low <= INT32_MAX ? (int32_t)low : (int32_t)((int64_t)low - 4294967296LL);
}

void race_results(Race *s) {
    int d = word32((int64_t)s->elapsed_ms - s->target_ms);
    s->time_points = d < 0 ? 3 - d / 3000 : clamp(3 - d / 5000, 1, 3);
    s->result_crashes = s->crashes;
    s->result_tricks = s->tricks;
    s->seconds = s->elapsed_ms / 1000;
}

void race_adjust_speed(Race *s, int delta) {
    int speed = s->speed;
    if (s->timed && s->remaining <= 0) {
        if (delta > 0) return;
        speed = word32((int64_t)speed + delta);
        delta = 0;
    }
    if (delta < 0 && s->half_drag) delta /= 2;
    if (delta > 0 && speed > 0x3c00) {
        // IMUL discards the high half before signed division.
        int margin = word32((int64_t)s->top + 0x300 - speed);
        delta = word32((int64_t)delta * margin) / 0x3200;
    }
    if (delta > 0 || speed > 0x500) speed = word32((int64_t)speed + delta);
    int cap = word32((int64_t)s->top + s->top / 4);
    if (speed > cap) speed = cap;
    s->speed = speed < 0 ? 0 : speed;
    s->display_speed = s->speed / 256;
}

void race_speed_band(Race *s) {
    if (!s->combo && s->speed >= s->top) s->speed = word32((int64_t)s->speed - 256);
    s->speed_band = s->speed >= s->top ? -1 : s->speed >= s->top / 2;
}

void race_pitch(Race *s) {
    int dir = s->keys & 2 ? -1 : s->keys & 4 ? 1 : 0;
    int rate = word32(s->rate + (int64_t)dir * s->accel);
    if (!dir || (dir < 0 ? rate > 0 : rate < 0)) rate /= 2;
    if (dir < 0) {
        int minimum = word32(-(int64_t)s->max_rate);
        if (rate < minimum) rate = minimum;
    } else if (dir > 0 && rate > s->max_rate) rate = s->max_rate;
    s->rate = rate;
    s->pitch = word32((int64_t)s->pitch + rate + (int64_t)dir * s->pitch_step);
}

void race_roll(Race *s) {
    if (s->keys & 32) s->roll = word32((int64_t)s->roll - s->roll_step);
    else if (s->keys & 16) s->roll = word32((int64_t)s->roll + s->roll_step);
}

void race_damp(Race *s) {
    s->pitch_drift -= clamp(s->pitch_drift, -1, 1);
}

void race_set_flag(Race *s) { s->flag_7458 = 1; }
void race_add(Race *s, int points) {
    s->points = word32((int64_t)s->points + points);
}

void race_reset(Race *s) {
    memset(s->spin, 0, sizeof s->spin);
    memset(s->flip, 0, sizeof s->flip);
    memset(s->barrel, 0, sizeof s->barrel);
    s->points = s->spins = s->flips = s->rolls = s->combo4 = s->combo9 = 0;
    s->prev_yaw = word32((int64_t)s->yaw + 0x80000);
    s->prev_pitch = word32((int64_t)s->pitch + 0x80000);
    s->prev_roll = word32((int64_t)s->roll + 0x80000);
}

// 4096 units per turn. Also sample the midpoint to catch skipped quadrants.
static int mark(int32_t q[4], int angle, int prev, int bias) {
    int now = word32((int64_t)angle + 0x80000);
    int midpoint = word32((int64_t)now + prev) / 2;
    q[(((uint32_t)angle + bias) >> 10) & 3] = 1;
    q[(((uint32_t)midpoint + bias) >> 10) & 3] = 1;
    return now;
}

static int visited(const int32_t q[4]) { return word32((int64_t)q[1] + q[2] + q[3]); }

static void bonus(Race *s, int32_t q[4], int points, int speed) {
    q[1] = q[2] = q[3] = 0;
    race_add(s, points);
    emit(s, RACE_SOUND, 8);
    race_adjust_speed(s, speed);
}

void race_sample(Race *s) {
    s->prev_yaw = s->sample_yaw = mark(s->spin, s->yaw, s->prev_yaw, 512);
    s->prev_pitch = s->sample_pitch = mark(s->flip, s->pitch, s->prev_pitch, 256);
    s->prev_roll = s->sample_roll = mark(s->barrel, s->roll, s->prev_roll, 512);
    if (!(((uint32_t)s->yaw + 128) & 0xd00) && visited(s->spin) == 3) {
        s->spins = word32((int64_t)s->spins + 1);
        bonus(s, s->spin, word32(2LL + s->flips + s->rolls), 0x500);
    }
    if (word32((int64_t)visited(s->flip) + s->flip[0]) == 4) {
        s->flips = word32((int64_t)s->flips + 1);
        bonus(s, s->flip, word32(2LL + s->spins + s->rolls), 0x300);
    }
    if (word32((int64_t)visited(s->barrel) + s->barrel[0]) == 4) {
        s->rolls = word32((int64_t)s->rolls + 1);
        bonus(s, s->barrel, word32(2LL + s->spins + s->flips), 0x600);
    }
}

void race_score(Race *s) {
    int n = visited(s->spin);
    if (n == 3) {
        s->spins = word32((int64_t)s->spins + 1);
        race_add(s, 2);
    } else if (s->spin[0]) {
        // 0042a82a checks individual nonzero marks, not their sum.
        int partial = !!s->spin[1] + !!s->spin[3] + !!s->spin[2];
        s->spins = word32((int64_t)s->spins + partial);
        race_add(s, partial);
    }
    if (visited(s->barrel) == 3) {
        s->rolls = word32((int64_t)s->rolls + 1);
        race_add(s, 2);
    }
    if (visited(s->flip) == 3) {
        s->flips = word32((int64_t)s->flips + 1);
        race_add(s, 2);
    }
    if (s->points) {
        emit(s, RACE_SOUND, s->points >= 1 && s->points <= 9 ? s->points + 7 : 17);
        s->combo = word32((int64_t)s->combo + s->points);
        if (s->combo > 3 && !s->inhibit4) s->combo4 = 1;
        if (s->combo > 8) s->combo9 = 1;
    }
    if (!s->mode && !s->timed && !s->award_busy) {
        if (s->rolls) s->award = 11;
        if (s->points > 12) s->award = 5;
        if (s->flips && s->spins) s->award = 3;
    }
    s->speed = word32(s->speed + (int64_t)s->points * 0x500);
    s->points = 0;
}

// Signed x86 SAR rounds towards negative infinity.
static int floor_div(int x, int divisor) {
    return x / divisor - (x % divisor < 0);
}

void race_center(Race *s, int step) {
    static const int wobble[8] = {0,16,32,16,0,-16,-32,-16};
    if (s->clearance || s->finished) return;
    if (s->backwards) {
        int drift = word32((int64_t)s->effective_yaw + wobble[s->frame & 7]);
        s->yaw = word32(s->yaw + (int64_t)clamp(drift, -1, 1) * step);
        if (!(s->frame & 15)) s->combo = word32((int64_t)s->combo + 1);
    } else {
        if (abs(floor_div(s->yaw, 32)) < 4) step /= 4;
        // Both positive checks occur in the original.
        if (s->yaw > 0) s->yaw = word32((int64_t)s->yaw - step);
        if (s->yaw > 0) s->yaw = word32((int64_t)s->yaw - step);
        if (s->yaw < 0) s->yaw = word32((int64_t)s->yaw + step);
    }
}

void race_axis(Race *s) {
    // The original overrides the computed target outside [40,600].
    int target = s->axis < 40 ? -384 : s->axis > 600 ? 384 :
        clamp((s->axis - clamp(s->axis, 300, 340)) * 3 / 2, -384, 384);
    int change = word32((int64_t)target - s->yaw) / 3;
    if (s->clearance) {
        change = abs(target) > 128 ? clamp(target, -128, 128) : clamp(change, -80, 80);
        s->yaw = word32((int64_t)s->yaw + change);
        return;
    }
    change = clamp(change, -50, 50);
    s->yaw = word32((int64_t)s->yaw + change);
    int dir = clamp(change, -1, 1);
    s->lane = word32((int64_t)s->lane + dir);
    int distance = (int64_t)dir * s->yaw > 0 ? s->width : 256;
    s->lateral = word32(s->lateral + (int64_t)dir * distance);
}

void race_keys(Race *s) {
    if (!(s->keys & 9)) {
        race_center(s, 32);
        if (!s->backwards) {
            int z = floor_div(s->yaw, 32);
            if (z < 0) s->lateral += -1 + z * 16;
            if (z > 1) s->lateral += 1 - z * 16;
        }
        return;
    }
    int dir = s->keys & 1 ? -1 : 1;
    s->last_dir = dir;
    s->lane += dir < 0 ? -1 : s->clearance ? 1 : 5;
    if (!s->clearance) {
        s->lateral += dir * s->width;
        race_adjust_speed(s, -128);
        if (dir < 0 || (s->keys & 2)) race_adjust_speed(s, -128);
    }
    if (dir < 0 && s->lane < 0) s->lane = 0;
    if (dir > 0 && s->lane > 80) s->lane = 80;
    if (!s->clearance) {
        int limit = !s->backwards && dir * s->effective_yaw >= 384;
        if (limit) race_skid_sound(s);
        else race_steer_sound(s);
        if (limit) return;
    }
    s->yaw += dir * (s->clearance ? 64 : 32);
    if ((s->clearance && abs(s->yaw) > 384) || s->yaw * dir < 0)
        s->yaw += dir * 32;
}

void race_steer(Race *s) {
    s->width = 1024 + 256 * clamp(abs(floor_div(s->effective_yaw, 128)), 0, 4);
    if (s->wide) s->width *= 2;
    if (!s->clearance && s->backwards)
        s->keys = (s->keys & ~9) | ((s->keys & 1) << 3) | ((s->keys & 8) >> 3);
    if (s->analog) race_axis(s);
    else race_keys(s);
    if (s->yaw < 0) s->yaw += 4096;
    if (s->yaw > 2048) s->yaw -= 4096;
    int angle = s->yaw & 4095;
    s->backwards = angle > 1280 && angle < 2816;
    s->effective_yaw = s->backwards ? 2048 - angle : s->yaw;
}

void race_crash(Race *s, int reason) {
    if (s->crashed || s->finished) return;
    emit(s, RACE_EFFECT, 2);
    emit(s, RACE_STOP, 0);
    s->reason = reason;
    s->crashed = 1;
    s->award = s->crash_frame = s->speed = s->display_speed = s->yaw = 0;
    emit(s, RACE_SOUND, 35);
    s->pitch_drift = s->seed & 255;
    ++s->crashes;
    s->roll_drift = s->ticks & 255;
    s->drift = (s->seed & 15) - 8;
    if (reason == 16) {
        s->pitch_drift /= 2;
        s->drift /= 2;
        s->roll_drift = (s->roll & 2048) ? -192 : 192;
    } else if (reason == 17) {
        s->drift /= 2;
        s->roll_drift /= 2;
        s->pitch_drift = s->pitch < 0 ? 256 : -256;
    }
    s->impact[0] = s->impact[1] = s->impact[2] = 0;
    s->impact[3] = (s->seed & 15) - 8;
    s->impact[4] = -13;
    s->impact[5] = 40;
}

void race_land(Race *s) {
    if (s->timed && s->remaining <= 0) race_adjust_speed(s, -1280);
    if (s->air_frames > 4) {
        emit(s, RACE_EFFECT, 1);
        if (s->y < 0x19000) {
            emit(s, RACE_STOP, 0);
            s->air_time = word32((int64_t)s->clock_ms - 10000);
            s->air_active = 0;
            if (s->air_frames > 8) race_score(s);
            emit(s, RACE_SOUND, 37);
        }
    }
    if (s->air_frames > 2) {
        int roll = s->roll & 4095;
        if (roll > 640 && roll < 3456) {
            strcpy(s->message, "LAND Roll DEATH!       ");
            race_crash(s, 16);
        } else if (roll > 528 && roll < 3568) {
            strcpy(s->message, "Two Wheel!");
            if (!s->two_wheel) {
                ++s->combo;
                s->wheel_timer = 2;
            }
            s->two_wheel = 1;
        }
    }
    int pitch = s->pitch & 4095;
    if (pitch > 640 && pitch < (s->backwards ? 3455 : 3840)) {
        strcpy(s->message, s->backwards ? "BPITCH DEATH!       " : "PITCH DEATH!       ");
        race_crash(s, 17);
    }
    if (s->ground > 440 || s->jump_fault || s->clearance < -25) {
        strcpy(s->message, "Missed Jump DEATH! ");
        s->missed = 1;
        race_crash(s, 0);
    }
    s->clearance = s->jump_state = s->air_frames = 0;
    s->y = s->ground * 256;
}

void race_spawn(Race *s) {
    for (int i = 0; i < 3; ++i) s->history[i] = s->history_seed;
    s->limit = 410;
    s->lateral = 320 * 256;
    s->y = 330 * 256;
    s->jump_fault = s->clearance = s->jump_state = s->motion = 0;
    s->yaw = s->roll = s->display_speed = s->speed = 0;
    memset(s->impact, 0, sizeof s->impact);
    s->two_wheel = s->pitch_drift = s->roll_drift = s->drift = 0;
    s->combo = s->reset_flag = s->missed = 0;
    s->pitch = 100;
    s->start_flag = 1;
    race_reset(s);
    race_clear_effects(s);
    s->bias = s->bias_enabled = 0;
}

void race_track_event(Race *s) {
    if (s->next_code == 15) s->jump_fault = 0;
    switch (s->code) {
    case 2: emit(s, RACE_SOUND, 0); break;
    case 3: emit(s, RACE_SOUND, 52); break;
    case 4: emit(s, RACE_SOUND, 53); break;
    case 5: race_adjust_speed(s, 2560); break;
    case 6: if (s->pitch_step) s->pitch_drift += 40; break;
    case 7: if (s->pitch_step) s->pitch_drift -= 40; break;
    case 11: s->wide = 1; break;
    case 12: s->wide = 0; break;
    case 13: s->start_flag = 0; break;
    case 14: s->finished = s->end = 1; break;
    case 16: s->jump_fault = 1; break;
    case 18:
    case 19:
        s->bias_enabled = 1;
        s->bias = s->code == 18 ? 6 : -4;
        break;
    default:
        if (s->code > 100) emit(s, RACE_SOUND, s->code - 100);
    }
}

void race_engine(Race *s) {
    if (s->key_edge && s->key_held) {
        s->key_edge = 0;
        emit(s, RACE_SOUND, 0);
    }
    if (!s->engine_enabled) return;
    if (!s->air_active) {
        emit(s, RACE_ENGINE, 31);
        s->engine_slot = s->sound_result;
        s->air_active = s->clock_ms;
        return;
    }
    int pitch;
    if (s->clearance) {
        // The repeated test of bit 1 in the original makes its -2 path unreachable.
        pitch = s->engine_pitch + ((s->keys & 2) ? 2 : -1);
    } else {
        int v = s->display_speed;
        pitch = v / 25 < 3 ? v % 25 + 8 * (v / 25) : 24 + 2 * (v - 70);
    }
    s->engine_pitch = clamp(pitch, 1, 90);
    emit(s, RACE_CHANNEL, s->engine_slot);
    emit(s, RACE_FREQUENCY, 24000 + 500 * s->engine_pitch);
}

void race_motion(Race *s) {
    s->curve = s->track_curve * 512;
    s->left = s->track_left - 2 * s->lane;
    s->right = s->track_right - 2 * s->lane;
    s->pitch_target = 100 + 20 * s->track_pitch;
    s->roll_target = 20 * s->track_roll;
    race_control(s);
    race_engine(s);
    if (!(s->parity & 1)) {
        int dir = clamp(s->lane - 40, -1, 1);
        s->lateral += dir * 256;
        s->lane -= dir;
    }
    if (s->advance) {
        if (s->ramp < 0) {
            if (s->jump_state < 400) s->jump_state += 300;
        } else if (s->ramp > 0) {
            s->jump_state += (s->speed / s->ramp_scale / 2 + 80) * s->ramp;
            if (!s->clearance) s->y -= 256;
        }
    }
    s->lane = clamp(s->lane, 0, 80);
    s->screen_y = floor_div(s->y, 256);
    s->clearance = s->ground - s->screen_y;
    if (!s->advance) return;
    if (s->clearance <= 0) {
        race_land(s);
    } else {
        s->jump_state -= 200;
        s->y -= s->jump_state;
        ++s->air_frames;
    }
}

void race_impact(Race *s) {
    // Doubling wraps during the 61-frame crash sequence.
    s->drift = (int32_t)((uint32_t)s->drift * 2u);
    s->pitch += s->pitch_drift;
    s->roll += s->roll_drift;
    for (int i = 0; i < 3; ++i) s->impact[i] += s->impact[i+3];
}

void race_impact_frame(Race *s) {
    emit(s, RACE_SERVICE, 0);
    s->active_sound = s->sound_result;
    race_impact(s);
    if (++s->crash_frame > 60) s->crash_frame = s->yaw = s->crashed = 0;
    emit(s, RACE_AUDIO, 0);
}

void race_control(Race *s) {
    if (s->crash_edge && s->crash_held) {
        s->crash_edge = 0;
        race_crash(s, 0);
        s->crash_counter = 0;
    }
    s->lateral -= s->curve;
    race_steer(s);
    race_orient(s);
    if (s->clearance) {
        race_adjust_speed(s, s->car_type == 8 ? 64 : -32);
    } else if (s->keys & 2) {
        ++s->engine_pitch;
        int power = s->thrust;
        if (s->gear == 1) power += 256;
        if (s->gear < 0) power -= power / 4;
        if (!(s->keys & 9)) race_adjust_speed(s, s->speed_band ? power/2 : power);
    } else if (s->keys & 4) {
        race_adjust_speed(s, -512);
        if (word32((int64_t)s->clock_ms - s->brake_ms) > 1500) s->brake_ms = s->clock_ms;
    } else {
        if (s->display_speed < 20) race_adjust_speed(s, 256);
        if (s->display_speed < 50) race_adjust_speed(s, 64);
        if (s->coast_low < s->display_speed) race_adjust_speed(s, -64);
        else s->gear = 0;
        if (s->coast_high < s->display_speed) race_adjust_speed(s, -64);
    }

    int extra = s->backwards || s->two_wheel ? 0 : word32(abs(floor_div(s->yaw, 32)) * 768LL);
    s->inner_left = s->lateral - 17920;
    s->inner_right = s->lateral + 17920;
    s->outer_left = s->inner_left - (s->yaw > 64 ? 0 : extra);
    s->outer_right = s->inner_right + (s->yaw < -64 ? 0 : extra);
    if (s->two_wheel) {
        s->outer_left = s->lateral - 8960;
        s->outer_right = s->lateral + 8960;
    }
    race_contact(s);
    race_speed_band(s);
    s->interval = 25 + (s->display_speed > 100 ? 0 : (100-s->display_speed)/3);
    if (s->slow_mode) s->interval = 1000;
    if (s->finished) s->interval = 35;
    if (s->timed && s->remaining < 1) {
        if (s->display_speed < 2) s->overtime += s->overtime/4 + 10;
        if (s->overtime > 600) {
            s->end = 0;
            s->expired = 1;
        }
        s->interval += s->overtime;
    }
    if (s->advance && !s->finished) s->elapsed_ms += s->interval;
    if (s->clearance && s->air_frames > 2 && !(s->air_frames & 3))
        s->yaw += s->last_dir * 32;
    if (s->advance) {
        if (s->code == 1) {
            emit(s, RACE_EFFECT, 1);
            race_adjust_speed(s, 7680);
            emit(s, RACE_SOUND, 1);
        }
        race_track_event(s);
    }
    if (s->countdown) --s->countdown;
    if (s->grace) --s->grace;
    else if (s->combo) {
        --s->combo;
        ++s->tricks;
        race_trail(s, s->inner_left, s->trail_y, 0);
        race_trail(s, s->inner_right, s->trail_y, 1);
    }
}

void race_orient(Race *s) {
    static const int wobble[32] = {
        0,1,2,3,2,0,-2,-3,-2,-1,0,2,2,3,2,0,
        -2,-3,-2,-2,0,1,3,3,1,0,-1,-3,-3,-1,0,0
    };
    race_sample(s);
    if (s->clearance) {
        if (s->car_type == 11) s->roll += 8 * clamp(512 - s->roll, -1, 1);
        s->pitch += s->pitch_drift;
        race_damp(s);
        // The takeoff button must be released before it can rotate the car.
        if (!(s->keys & (s->roll_first ? 16 : 2)) && !s->flag_7458)
            race_set_flag(s);
        if (s->air_frames == 2) race_reset(s);
        if (s->air_frames > 0) {
#ifdef __vita__
            extern unsigned vita_air_step(int32_t *,int32_t *);
            unsigned axes=vita_air_step(&s->pitch,&s->roll);
            if (axes & 2) s->rate=0;
            else if (s->roll_first || s->flag_7458) race_pitch(s);
            if (!(axes & 1) && (!s->roll_first || s->flag_7458)) race_roll(s);
#else
            if (s->roll_first) {
                if (s->flag_7458) race_roll(s);
                race_pitch(s);
            } else {
                if (s->flag_7458) race_pitch(s);
                race_roll(s);
            }
#endif
            race_sample(s);
        }
        return;
    }

    s->flag_7458 = s->pitch_drift = s->rate = 0;
    s->pitch = s->backwards ? -s->pitch_target : s->pitch_target;
    if (!s->two_wheel) {
        s->roll = s->roll_target;
        return;
    }
    s->roll += 2 * wobble[s->frame & 31];
    if (s->keys & 1) s->roll -= 48;
    else if (s->keys & 8) s->roll += 48;
    int angle = s->roll & 4095;
    if (angle > 896 && angle < 3200) {
        strcpy(s->message, "2W Roll DEATH!       ");
        race_crash(s, 16);
    } else if (angle <= 496 || angle >= 3600) {
        s->combo += 2;
        s->two_wheel = 0;
        strcpy(s->message, "Landed Two Wheel!");
        if (!s->timed && !s->award_busy && s->wheel_timer > 4) s->award = 7;
    } else {
        s->two_wheel = 1;
        if (!(s->frame & 7)) {
            ++s->wheel_timer;
            ++s->combo;
        }
    }
}

int race_sound(Race *s, int id) {
    emit(s, RACE_SOUND, id);
    return 0;
}

// Both fixed pools use a zero lifetime to indicate a free slot.
void race_clear_effects(Race *s) {
    for (int i = 0; i < 16; ++i) {
        s->sparks[i*4 + 2] = 0;
        s->trails[i*5 + 2] = 0;
    }
}

static void enqueue(Race *s, int32_t *pool, int stride, int life, int x, int y, int side) {
    if (s->inhibit4) {
        x /= 2;
        y /= 2;
    }
    if (!(s->seed & 3)) race_sound(s, 38);
    for (int i = 0; i < 16; ++i) {
        int32_t *slot = pool + stride * i;
        if (slot[2]) continue;
        slot[0] = floor_div(x, 256);
        slot[1] = stride == 4 ? floor_div(y, 256) : y;
        slot[2] = life;
        slot[stride-1] = side;
        break;
    }
}

void race_spark(Race *s, int x, int y, int side) {
    s->countdown = 3;
    enqueue(s, s->sparks, 4, 8, x, word32((int64_t)y + 4096), side);
}

void race_trail(Race *s, int x, int y, int side) {
    s->grace = 5;
    enqueue(s, s->trails, 5, 32, x, word32((int64_t)y + 60), side);
    if (s->combo4 && word32((int64_t)s->ticks - s->reset_flag) > 900) {
        race_sound(s, 24);
        s->reset_flag = s->ticks;
    }
    if (s->combo9 && (s->frame & 1)) race_sound(s, 23);
}

// The turn test can change the debug text and marker even when a subsequent
// check finds no wall contact and cancels the crash.
static int turn_reason(Race *s, int left, int right) {
    if (!s->mean_curve && !s->backwards &&
        abs(s->effective_yaw) > (s->turn_assist ? 768 : 448)) {
        s->history[0] = 0;
        if (s->turn_assist) {
            s->extreme_yaw = s->effective_yaw;
            strcpy(s->message, "Extreme TURN DEATH 2!       ");
        } else {
            strcpy(s->message, "Extreme TURN DEATH 1!       ");
        }
        return 8;
    }
    if (s->turn_assist || s->display_speed <= 25 || abs(s->mean_curve) < 2)
        return 0;
    int limit = s->turn_factor > 4 ? clamp(65 - s->turn_factor/2, 40, 65) : 75;
    int negative = s->mean_curve < 0;
    int wrong_way = s->keys & (negative ? 8 : 1);
    int sharp = negative ? s->track_curve <= -4 : s->track_curve >= 4;
    int aligned = negative ? s->effective_yaw < 0 : s->effective_yaw >= 32;
    if (!wrong_way && (!sharp || aligned || s->display_speed <= limit)) return 0;
    if (wrong_way)
        strcpy(s->message, negative ? "LEFT TURN DEATH!       " : "Right TURN DEATH!       ");
    else
        strcpy(s->message, "FAST TURN DEATH!       ");
    s->history[0] = negative ? right : left;
    return negative ? 1 : 8;
}

void race_contact(Race *s) {
    if (s->clearance) return;
    int left = s->left * 256;
    int right = s->right * 256;
    s->wall_code = s->code;
    s->mean_curve = (s->track_curve + s->ahead[0] + s->ahead[1] + s->ahead[2]) / 4;
    int reason = turn_reason(s, left, right);
    int drag = 0;
    if (s->outer_left < left || s->outer_right > right) {
        int side = s->outer_left < left ? 0 : 1;
        int dir = side ? -1 : 1;
        int edge = side ? right : left;
        if (s->two_wheel) {
            strcpy(s->message, "Two Wheel Wall Slam  ");
            reason = 8;
            s->history[0] = edge;
        }
        emit(s, RACE_EFFECT, 1);
        s->last_dir = dir;
        drag = side ? s->outer_right - right : left - s->outer_left;
        // The left wall only corrects half of the overlap.
        s->lateral += dir * (1024 + (side ? drag : drag/2));
        race_spark(s, edge - dir * 4096, s->y, side);
        if (s->keys & (side ? 1 : 8)) drag /= 2;
        else emit(s, RACE_SOUND, 33);
        if (!s->backwards && dir * s->yaw > -32) {
            if (dir * s->yaw < 96) s->yaw += dir * 32;
            if (dir * s->mean_curve > 4 && dir * s->yaw < 128) {
                s->yaw += dir * 32;
                emit(s, RACE_SOUND, 36);
            }
        }
        if (s->wall_code == 8 + side || s->wall_code == 10) {
            reason = side ? 1 : 8;
            s->history[0] = edge;
            strcpy(s->message, side ? "Death Wall 2! " : "Death Wall 1! ");
        }
    } else reason = 0;
    if (reason) {
        race_crash(s, reason);
        if (s->history[0]) {
            s->history[1] = s->y;
            s->history[2] = 48;
            s->history_seed = 1;
        }
    }
    if (!(s->keys & 2)) drag /= 2;
    race_adjust_speed(s, -drag * 64 / s->thrust);
}

void race_start(Race *s) {
    s->engine_enabled = 0;
    race_spawn(s);
    race_clear_effects(s);
    s->y = s->elapsed_ms = s->tricks = s->crashes = 0;
    s->stat_a = s->stat_b = s->overtime = 0;
    s->finished = s->wide = s->reset_73d8 = 0;
    memcpy(s->message, "track", 5);
    size_t n = 0;
    while (n < sizeof s->track_name && s->track_name[n]) ++n;
    memcpy(s->message + 5, s->track_name, n);
    s->message[5+n] = 0;
    if (s->mode == 1) s->y = 330*256;
    s->award = s->award_busy = 0;
}

static void tire_sound(Race *s, int32_t *last) {
    if (!s->clearance && word32((int64_t)s->clock_ms - *last) > 250) {
        emit(s, RACE_SOUND, 34);
        *last = s->clock_ms;
    }
}

void race_skid_sound(Race *s) { tire_sound(s, &s->skid_ms); }
void race_steer_sound(Race *s) { tire_sound(s, &s->steer_ms); }

uint32_t race_swap_axes(uint32_t keys) {
    return (keys & ~0x36u) | ((keys & 0x30u) >> 3) | ((keys & 6u) << 3);
}

int race_buttons(Race *s) {
    int keys = 0;
    static const int bits[8] = {2,4,1,8,16,32,64,128};
    for (int i = 0; i < 8; ++i)
        if (s->pad[i]) keys |= bits[i];
    if (keys & 15) s->roll_first = 1;
    // The keypad array spans scan codes 0x47 through 0x51.
    const int32_t *k = s->keypad;
    const int32_t *a = s->arrows;
    int direction = 0;
    if (a[0] || k[1] || k[0] || k[2]) direction |= 2;
    if (a[8] || k[9] || k[8] || k[10]) direction |= 4;
    if (a[3] || k[4] || k[0] || k[8]) direction |= 1;
    if (a[5] || k[6] || k[2] || k[10]) direction |= 8;
    if (direction) s->roll_first = 0;
    keys |= direction;
    if (s->action_a || s->action_b) keys |= 16;
    if (s->action_c || s->action_d || s->action_e) keys |= 32;
    if (keys & 15) s->analog = 0;
    return keys;
}

void race_input(Race *s) {
    s->keys = race_buttons(s);
    int movement = word32((int64_t)s->delta_x + s->delta_y);
    // The original signed absolute value leaves INT32_MIN negative.
    if (movement > 2 || (movement < -2 && movement != INT32_MIN)) s->analog = 1;
    s->axis = word32((int64_t)s->axis + s->delta_x);
    s->axis_y = word32((int64_t)s->axis_y + s->delta_y);
    s->delta_x = s->delta_y = 0;
    if (s->analog) {
        int center = floor_div(s->lateral, 256);
        if (s->axis < center - 40) {
            s->turn_distance = word32((int64_t)center - 40 - s->axis);
            s->keys |= 1;
        } else if (s->axis > center + 40) {
            s->turn_distance = word32((int64_t)s->axis - center - 40);
            s->keys |= 8;
        }
        if (s->buttons[0]) s->keys |= 2;
        if (s->buttons[1]) s->keys |= 4;
    }
    if (s->advance) {
        s->turn_factor = word32((int64_t)s->turn_factor + 1);
        if (s->keys & 13) s->turn_factor = 0;
    }
    if (s->roll_first && !s->clearance) s->keys = (int)race_swap_axes(s->keys);
    if (s->demo && s->keys) {
        s->demo = 0;
        s->expired = 1;
    }
}
