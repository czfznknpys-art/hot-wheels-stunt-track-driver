#include "trackio.h"

Devices devices;
Race race;
Scene scene;
ModelBank bank;

void setup_actions(DeviceClock ticks) {
    action_input.devices = &devices;
    action_input.ticks = ticks;
}

int key_bound(int key) {
    return devices.notify[key] == &action_input.notify;
}

uint32_t *levels(void) { return devices.level; }
uint32_t *latches(void) { return devices.latch; }
uint32_t *stamps(void) { return devices.stamp; }
int32_t *sparks(void) { return race.sparks; }
int32_t *trails(void) { return race.trails; }
void effects_setup(int combo, int lateral, int inhibit, int speed, int seed) {
    race.combo4 = combo;
    race.lateral = lateral;
    race.inhibit4 = inhibit;
    race.display_speed = speed;
    race.seed = seed;
}
