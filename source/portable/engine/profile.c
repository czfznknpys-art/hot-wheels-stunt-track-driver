#include "../../race/race.h"
#include "difficulty.h"
#include "../bytes.h"
#include "../../tracks/tracks.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/*
 * SAVES/PROFILE0.VIT and PROFILE1.VIT are alternating snapshots. No original
 * DAT file is opened for writing. Each snapshot contains the four bytes STP1,
 * a little-endian generation, the exact PC records TIMES.DAT (480 bytes),
 * ONOFF.DAT (28), WHEEL.DAT (240), then a little-endian FNV-1a checksum of
 * the preceding 756 bytes. Keep the newest valid copy intact during a save.
 * Championship stage and stage times are session state only.
 */
enum {
    GENERATION_AT = 4,
    TIMES_AT = GENERATION_AT + 4,
    SWITCHES_AT = TIMES_AT + 480,
    WHEEL_AT = SWITCHES_AT + 7 * 4,
    CHECKSUM_AT = WHEEL_AT + 12 * 20,
    PROFILE_SIZE = CHECKSUM_AT + 4
};
typedef struct {
    uint8_t bytes[PROFILE_SIZE];
} Profile;

static const char *const slot_names[] = {"PROFILE0.VIT", "PROFILE1.VIT"};

static uint32_t checksum(const Profile *p) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < CHECKSUM_AT; ++i)
        hash = (hash ^ p->bytes[i]) * 16777619u;
    return hash;
}

static WheelSlot read_wheel(const Profile *p, unsigned i) {
    const uint8_t *slot = p->bytes + WHEEL_AT + 20*i;
    return (WheelSlot){
        .x = stunt_read_i32(slot), .y = stunt_read_i32(slot + 4),
        .enabled = stunt_read32(slot + 8), .frame = stunt_read32(slot + 12),
        .model = stunt_read32(slot + 16)
    };
}

static void write_wheel(Profile *p, unsigned i, const WheelSlot *wheel) {
    uint8_t *slot = p->bytes + WHEEL_AT + 20*i;
    stunt_write32(slot, (uint32_t)wheel->x);
    stunt_write32(slot + 4, (uint32_t)wheel->y);
    stunt_write32(slot + 8, wheel->enabled);
    stunt_write32(slot + 12, wheel->frame);
    stunt_write32(slot + 16, wheel->model);
}

static int valid_records(const Profile *p) {
    unsigned enabled = 0;
    for (unsigned i = 0; i < 12; ++i) {
        WheelSlot slot = read_wheel(p, i);
        if (slot.model < 1 || slot.model > 12 || slot.frame >= 12 ||
            slot.x < 0 || slot.x >= 640 || slot.y < 0 || slot.y >= 480)
            return 0;
        if (slot.enabled) ++enabled;
    }
    return enabled != 0;
}

static uint32_t generation(const Profile *p) {
    return stunt_read32(p->bytes + GENERATION_AT);
}

static int save_path(char path[512], const char *name) {
    if (!root_path || !*root_path) return 0;
    int n = snprintf(path, 512, "%s/SAVES/%s", root_path, name);
    return n > 0 && n < 512;
}

/* Distinguish an unreadable slot from a missing or interrupted write.
 * A transient I/O error must not select the unreadable slot for overwrite. */
static int read_record(const char *name, void *dst, size_t size) {
    char path[512];
    if (!save_path(path, name)) return -1;
    FILE *file = fopen(path, "rb");
    if (!file) return errno == ENOENT ? 0 : -1;
    int exact = fread(dst, 1, size, file) == size && fgetc(file) == EOF;
    int failed = ferror(file);
    if (fclose(file) != 0 || failed) return -1;
    return exact;
}

static int read_slot(int index, Profile *p) {
    int result = read_record(slot_names[index], p->bytes, PROFILE_SIZE);
    if (result != 1) return result;
    return !memcmp(p->bytes, "STP1", 4) && stunt_read32(p->bytes + CHECKSUM_AT) == checksum(p) && valid_records(p);
}

/* Return -1 on I/O failure, 0 for a new profile or 1 for a recovered copy. */
static int latest_profile(Profile *p, int *next) {
    Profile second;
    int first_ok = read_slot(0, p);
    int second_ok = read_slot(1, &second);
    if (first_ok < 0 || second_ok < 0) return -1;
    if (second_ok && (!first_ok || (uint32_t)(generation(&second) - generation(p)) < 0x80000000u)) {
        *p = second;
        *next = 0;
        return 1;
    }
    *next = first_ok ? 1 : 0;
    return first_ok;
}

int profile_load(App *a) {
    Profile p;
    int next;
    int loaded = latest_profile(&p, &next);
    a->save_error = 1;
    if (loaded < 0) return 0;
    if (!loaded) {
        if (read_record("TIMES.DAT", p.bytes + TIMES_AT, 480) != 1 ||
            read_record("ONOFF.DAT", p.bytes + SWITCHES_AT, 28) != 1 ||
            read_record("WHEEL.DAT", p.bytes + WHEEL_AT, 240) != 1 ||
            !valid_records(&p)) return 0;
    }
    times_unpack(&a->times, p.bytes + TIMES_AT);
    for (unsigned i = 0; i < 7; ++i)
        a->available[i] = stunt_read32(p.bytes + SWITCHES_AT + 4*i);
    for (unsigned i = 0; i < 12; ++i)
        a->wheel[i] = read_wheel(&p, i);
    int first = 0;
    for (int i = 0; i < 12; ++i) {
        if (!a->wheel[i].enabled) continue;
        if (!first) first = (int)a->wheel[i].model;
        if (a->car == (int)a->wheel[i].model) {
            first = a->car;
            break;
        }
    }
    a->car = first;
    a->award = 0;
    a->save_error = 0;
    return 1;
}

int profile_save(App *a) {
    Profile p;
    char path[512];
    int next;
    int loaded = latest_profile(&p, &next);
    a->save_error = 1;
    if (loaded < 0 || !save_path(path, slot_names[next])) return 0;
    memcpy(p.bytes, "STP1", 4);
    stunt_write32(p.bytes + GENERATION_AT, loaded ? generation(&p) + 1u : 1u);
    times_pack(&a->times, p.bytes + TIMES_AT);
    for (unsigned i = 0; i < 7; ++i)
        stunt_write32(p.bytes + SWITCHES_AT + 4*i, a->available[i]);
    for (unsigned i = 0; i < 12; ++i)
        write_wheel(&p, i, &a->wheel[i]);
    if (!valid_records(&p)) return 0;
    stunt_write32(p.bytes + CHECKSUM_AT, checksum(&p));
    FILE *file = fopen(path, "wb");
    if (!file) return 0;
    int ok = fwrite(p.bytes, 1, PROFILE_SIZE, file) == PROFILE_SIZE;
    if (fclose(file) != 0 || !ok) return 0;
    Profile check;
    if (read_slot(next, &check) != 1 || memcmp(check.bytes, p.bytes, PROFILE_SIZE)) return 0;
    a->save_error = 0;
    return 1;
}

int profile_finish(App *a, int rolls, int flips, int spins, int points, int wheel_timer) {
    a->medal=0;
    Race summary={.elapsed_ms=a->info[8],.target_ms=a->info[13]};
    race_results(&summary);
    a->stars=summary.time_points>5?5:summary.time_points;
    int seconds = summary.seconds;
    if (seconds < 0) seconds = 0;
    if (seconds > 599) seconds = 599;
    a->award = 0;
    WheelRewards rewards = {0};
    memcpy(rewards.slots, a->wheel, sizeof(a->wheel));
    unsigned group;
    if (a->mode == GRAND_PRIX) {
        if (a->stage < 1 || a->stage > 6 || a->course != a->stage) return 0;
        group = (unsigned)a->stage;
        TrackConfig track = {0};
        if (!track_config(&track, group, "data")) return 0;
        race_reward(&rewards, 1, (uint32_t)a->success, track.parameter);
        Championship series = {.stage = group};
        memcpy(series.seconds, a->seconds, sizeof(series.seconds));
        memcpy(series.unlocked, a->available, sizeof(series.unlocked));
        series.locked[group - 1] = !a->available[group - 1];
        championship_result_state(&series, (uint32_t)a->success, (uint32_t)seconds);
        memcpy(a->seconds, series.seconds, sizeof(a->seconds));
        memcpy(a->available, series.unlocked, sizeof(a->available));
    } else {
        if (a->mode == CUSTOM) {
            if (a->slot < 0 || a->slot > 3) return 0;
            group = 8u + (unsigned)a->slot;
        } else {
            if (a->mode != PRACTICE || a->course < 1 || a->course > 7) return 0;
            group = (unsigned)a->course;
        }
        /* The bridge supplies a race summary. Only one reveal may be pending. */
        stunt_reward(&rewards, a->mode == CUSTOM, 0, (uint32_t)rolls, points,
                     (uint32_t)flips, (uint32_t)spins);
        stunt_marker(&rewards);
        two_wheel_reward(&rewards, 0, wheel_timer);
        stunt_marker(&rewards);
    }
    if (rewards.running) {
        WheelSlot *slot = &a->wheel[rewards.pending];
        slot->enabled = 1;
        a->award = (int)slot->model;
    }
    if (a->success) {
        Placements placements = {0};
        times_insert(&a->times, group, seconds, &placements);
        if(a->difficulty==LEVEL_HARD || a->mode==CUSTOM)
            a->medal=placements.first?1:placements.second?2:placements.third?3:0;
        else for(int i=0;i<3;i++){
            if(seconds<=medal_target(a,a->difficulty,group,i)){
                a->medal=i+1;
                break;
            }
        }
    }
    return profile_save(a);
}
