#include "driver.h"
#include <string.h>

static int32_t tick(Driver *d) { return d->call(d,TICK,0); }
// Arithmetic in the driver wraps before signed comparisons and division.
static int32_t signed_word(int64_t value) {
    uint32_t low = (uint32_t)value;
    return low <= INT32_MAX ? (int32_t)low : -1 - (int32_t)~low;
}
static int32_t after(int32_t now, int32_t ms) {
    return signed_word((int64_t)now + ms);
}
static int read_frame(Driver *d, int frame) {
    return d->call(d, d->mode == 1 ? READ_CUSTOM : READ_INDEXED, frame);
}

static int next_piece(Driver *d) {
    // 00487bfc, 00487c8c and the identity/zero map at 00487d1c.
    static const int first[] = {0,44,79,124,169,251,299,368,425,495,611,645,695,805,904,1092,1152,1202};
    static const int last[] = {43,78,123,168,250,298,367,424,494,610,644,694,804,903,953,1151,1201,1251};
    int b = d->pieces[d->piece_index++];
    int type = b & 31;
    if (type >= 18) type = 0;
    ++d->pieces_seen;
    if (b & 128) {
        d->piece_index = 0;
        d->end = 1;
    }
    d->frame = first[type];
    d->piece_end = last[type];
    return (b & 128) != 0;
}

static void intro(Driver *d) {
    if (d->mode == 1) {
        d->call(d,SETUP_CUSTOM,0);
        d->piece_index = d->pieces_seen = 0;
        next_piece(d);
        d->engine = 1;
        return;
    }
    if (!read_frame(d,d->frame++)) return;
    for (;;) {
        int deadline = after(tick(d),33);
        d->start_flag = 0;
        d->call(d,APPLY_PALETTE,0);
        read_frame(d,d->frame++);
        d->call(d,APPLY_PALETTE,0);
        d->call(d,PRESENT,d->lane);
        d->active_sound = d->call(d,SOUND_SLOT,0);
        if (d->codes[d->frame] >= 0) break;
        while (tick(d) < deadline) {}
    }
    d->call(d,INPUT,0);
    d->analog = d->roll_first = 0;
    d->axis = 320;
    d->axis_y = 240;
    if (!d->mode) {
        d->call(d,PREPARE,0);
        d->call(d,APPLY_PALETTE,0);
        d->call(d,PRESENT,d->lane);
        memcpy(d->saved_palette,d->palette,sizeof d->palette);
        d->call(d,PALETTE_RANGE,80);
        d->call(d,LOOKUP,80);
        d->call(d,FADE,80);
        d->palette_flag = 0;
        d->call(d,APPLY_PALETTE,0);
    }
    d->call(d,COUNTDOWN,0);
    ++d->frame;
}

static void results(Driver *d) {
    if (d->discard) {
        d->points = d->result_crashes = d->result_tricks = d->seconds = 0;
        return;
    }
    int delta = signed_word((int64_t)d->elapsed - d->target);
    d->points = 3 - delta / (delta < 0 ? 3000 : 5000);
    if (d->points < 1) d->points = 1;
    d->result_crashes = d->crashes;
    d->result_tricks = d->tricks;
    d->seconds = d->elapsed / 1000;
}

static void show_award(Driver *d) {
    static const int ids[] = {0,2,6,3,7,10,4,9,0,11,5,1,8,0};
    if (d->demo || !d->award) return;
    d->award_busy = d->call(d,AWARD,ids[d->award]);
    if (d->award_busy) {
        d->marker = 1;
        d->marker_x = d->x;
        d->marker_y = d->y;
        d->marker_frame = 8 * (d->award + 1);
    }
    d->award = 0;
}

int driver_run(Driver *d) {
    static const int lights[] = {21,21,22,23,24,25,26,25,26,25,26,25,26,25,26,25,26,0};
    d->crash_counter = d->frame = d->piece_end = 0;
    d->lane = 40;
    d->paused = d->engine = 0;
    d->call(d,SPAWN,0);
    d->call(d,CLEAR_POOL,0);
    d->y = d->elapsed = d->tricks = d->crashes = 0;
    d->speed_sum = d->count = d->overtime = d->finished = d->wide = d->discard = 0;
    memcpy(d->message,"track",5);
    size_t n = 0;
    while (n < sizeof d->name && d->name[n]) ++n;
    memcpy(d->message+5,d->name,n);
    d->message[5+n] = 0;
    if (d->mode == 1) d->y = 330 * 256;
    d->award_busy = d->award = 0;
    d->call(d,STOP_AUDIO,0);
    d->air_time = after(d->clock_ms,-10000);
    d->air_active = 0;
    d->jam = d->call(d,OPEN_JAM,0);
    d->width = d->jam_width;
    d->height = d->jam_height;
    d->frame = 0;
    if (!d->mode) d->palette_flag = -1;
    if (!d->jam) return 1;

    intro(d);
    tick(d);
    int deadline = after(tick(d),1);
    d->interval = 60;
    d->elapsed = 0;
    d->length = d->jam_frames;
    int done = 0;
    do {
        d->call(d,AUDIO,0);
        d->active_sound = d->call(d,SOUND_SLOT,0);
        d->call(d,AUDIO,0);
        d->seed = signed_word(4LL * d->seed + d->parity + tick(d));
        if (d->crashed) d->call(d,CRASH,0);
        d->advance = 0;
        // ECX holds the deadline across calls. Equality still waits.
        if (!d->paused && tick(d) > deadline) {
            if (d->light) d->light = lights[d->light_index++];
            d->clock_ms = tick(d);
            deadline = after(d->clock_ms,d->interval);
            d->parity = signed_word((int64_t)d->parity + 1);
            d->call(d,FPS,0);
            d->frame_units = after(d->frame_units,1000);
            if (!read_frame(d,d->frame)) done = 1;
            else {
                d->call(d,AUDIO,0);
                d->call(d,APPLY_PALETTE,0);
                d->call(d,AUDIO,0);
                d->active_sound = d->call(d,SOUND_SLOT,0);
            }
            // Even the final failed read advances the simulation once.
            ++d->frame;
            if (d->frame > 100) d->gear = 0;
            if (d->mode == 1) {
                if (d->frame >= d->jam_frames) d->frame = 0;
                if (d->frame >= d->piece_end && next_piece(d)) done = 1;
            }
            if (d->codes[d->frame] == 17) deadline = after(deadline,2000);
            d->advance = 1;
            ++d->count;
            d->speed_sum = signed_word((int64_t)d->speed_sum + d->speed);
        }
        d->call(d,INPUT,0);
        d->call(d,AUDIO,0);
        if (d->advance) {
            show_award(d);
            d->call(d,MOTION,0);
            d->call(d,PRESENT,d->lane);
        }
        d->call(d,PUMP,0);
    } while (!d->abort && !d->expired && d->codes[d->frame] >= 0 && !done);

    if (d->codes[d->frame] < 0) d->call(d,END_TRACK,0);
    results(d);
    d->call(d,STOP_AUDIO,0);
    d->audio_flag = 0;
    d->call(d,FREE_FRAME,d->jam);
    d->call(d,CLOSE_JAM,0);
    return 0;
}
