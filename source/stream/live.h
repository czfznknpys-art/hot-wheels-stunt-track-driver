#ifndef STUNT_LIVE_H
#define STUNT_LIVE_H
#include <stdint.h>
#include <stddef.h>
/* Optional shared game-thread seed. Its lifetime must span bank reloads. */
void live_random_state(uint32_t *state);
/* Single device, serialize all calls. Input bytes are copied. NULL,0 omits an asset. */
int live_init(const void *sig, size_t sig_len, const void *tid, size_t tid_len);
/* Opt into repeating music and mixed-output headroom before the first render. */
void live_background(void);
int live_bank(const void *tid, size_t len);
/* Play one exact bank variant without advancing the random sequence. */
void live_variant(int id, int index);
void live_variant_hz(int id, int index, int hz);
void live_event(int kind, int id);
void live_render(int16_t *stereo, size_t frames);
void live_close(void);
#endif
