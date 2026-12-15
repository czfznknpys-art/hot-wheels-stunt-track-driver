#include <stdint.h>
#include "../../times.h"

static uint32_t canvas[640*480];
static uint32_t result_color(int i) { return (uint32_t)i; }
static int cues[32], count;

static void live_variant_hz(int id, int variant, int hz)
{
    if (variant || count > 30) __builtin_trap();
    cues[count++] = id;
    cues[count++] = hz;
}
#include "../engine/particles.inc"

void begin(uint32_t seed) { game_random_seed=seed; reset_fireworks(); }
int frame(int ms,int score) {
    count=0;
    if (!celebration(ms,score)) return 0;
    draw_fireworks();
    return 1;
}
uint32_t state(void) {return game_random_seed;}
int records(void) {return show.state.particles;}
const void *particles(void) {return show.list;}
const void *indices(void) {return show.pixels;}
uint32_t sample(int i) {return canvas[i];}
int events(void) {return count;}
int cue(int i) {return cues[i];}
