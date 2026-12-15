/* Adapter for 00422ee4, 00423048, 0042327c, 00423660 and 00423814.
 * The original code grows a contiguous array on each spawn. Reserve its
 * absolute upper bound once so pointers stay valid on every target. With
 * a 150 ms minimum separation and a 15 s show there are at most 100 rockets.
 * Each rocket can burst once into at most 500/2 + 19 sparks. */
/* The two recovery modules use Piece for distinct record layouts. */
#define Piece ResultPiece
#include "../../recovery/results/results.h"
#undef Piece
#include <string.h>

enum { MAX_ROCKETS = 15000/150, MAX_BURST = 500/2+19 };
static struct {
    Results state;
    uint32_t now;
    int started;
    ResultParticle list[MAX_ROCKETS*(1+MAX_BURST)];
    uint8_t pixels[640*480];
} show;

static uint32_t fireworks_service(enum ResultEvent event, int x, int y, uint32_t arg)
{
    (void)x;
    switch (event) {
    case CLOCK_MS:
        return show.now;
    case RANDOM_DRAW:
        return random15(&game_random_seed);
    case PLAY:
        live_variant_hz((int)arg,0,y);
        break;
    case CLEAR_640_480:
        memset(show.pixels,0,sizeof show.pixels);
        break;
    case SPAWN:
        rocket_spawn(&show.state,show.list);
        break;
    case UPDATE:
        rocket_update(&show.state,show.list,show.pixels);
        break;
    case GROW_LIST:
        /* Storage was reserved above. */
        break;
    default:
        break;
    }
    return 0;
}

static void reset_fireworks(void)
{
    show.state = (Results){0};
    show.started = 0;
}

int skip_fireworks(void)
{
    if (!show.state.active) return 0;
    show.state.buttons[0] = 1;
    result_fireworks(&show.state);
    return 1;
}

/* ms is relative to the last crash sound. A duplicate presentation must not
 * advance the simulation or replay a cue. Frames use the port's 60 Hz clock. */
static int celebration(int ms, int tricks)
{
    if (ms < 0 || tricks < 50) return 0;
    if (!show.started) {
        if (tricks > 500) tricks = 500;
        show.started = 1;
        show.state = (Results){
            .fps=60, .enabled=1, .sound=1, .active=1,
            .burst_size=tricks/2, .call=fireworks_service
        };
    } else if (!show.state.active) {
        return 0;
    } else if ((uint32_t)ms == show.now) {
        return 1;
    }
    show.now = (uint32_t)ms;
    result_fireworks(&show.state);
    return show.state.active;
}

static void draw_fireworks(void)
{
    uint32_t colors[16];
    for (int i=0; i<16; i++) colors[i] = result_color(i);
    for (int i=0; i<640*480; i++) canvas[i] = colors[show.pixels[i]];
}
