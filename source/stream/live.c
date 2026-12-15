#include "live.h"
#include "../times.h"
#include "stream.h"
#include "../race/race.h"
#include <stdlib.h>
#include <string.h>

/* Stable addresses for the callback context and every playing voice. */
enum { MAX_SAMPLES=544, MAX_BANKS=43, GROUPS=1000, VARIANTS=10 };
static struct {
    SoundDevice device;
    SoundStream stream;
    AudioClip samples[MAX_SAMPLES];
    AudioEffect effects[GROUPS][VARIANTS];
    int variants[GROUPS];
    void *music, *banks[MAX_BANKS];
    int count, bank_count, engine, active;
} live;

void live_close(void)
{
    for (int i=0; i<live.bank_count; ++i) free(live.banks[i]);
    free(live.music);
    memset(&live,0,sizeof live);
}

static void *copy_bytes(const void *bytes, size_t len)
{
    if (!bytes || !len) return NULL;
    void *p = malloc(len);
    if (p) memcpy(p,bytes,len);
    return p;
}

int live_bank(const void *tid, size_t len)
{
    if (!live.active || !tid || live.bank_count == MAX_BANKS) return 0;
    uint32_t count = audio_bank_count(tid,len);
    if (!count || count > (uint32_t)(MAX_SAMPLES-live.count)) return 0;
    void *bytes = copy_bytes(tid,len);
    if (!bytes) return 0;
    AudioClip *bank = &live.samples[live.count];
    for (uint32_t i=0; i<count; ++i) {
        if (!audio_bank_clip(bytes,len,i,&bank[i]) || bank[i].packed) goto invalid;
        for (int j=4; j<8; ++j)
            if (bank[i].name[j]<'0' || bank[i].name[j]>'9') goto invalid;
    }
    /* 00416398 / 00417364. The four digits before .WAV encode group and variant. */
    for (uint32_t i=0; i<count; ++i) {
        const char *p = bank[i].name+4;
        int group = (p[0]-'0')*100 + (p[1]-'0')*10 + (p[2]-'0');
        int variant = p[3]-'0';
        live.effects[group][variant] = (AudioEffect){live.count+(int)i,-1};
        live.variants[group] = variant+1;
    }
    live.count += (int)count;
    live.device.mixer.max_sample = live.count-1;
    live.banks[live.bank_count++] = bytes;
    return 1;
invalid:
    free(bytes);
    return 0;
}

int live_init(const void *sig, size_t sig_len, const void *tid, size_t tid_len)
{
    live_close();
    live.engine = -1;
    if (sig || sig_len) {
        live.music = copy_bytes(sig,sig_len);
        if (!live.music || !stream_load(&live.stream,live.music,sig_len)) goto failed;
    }
    if (!sound_init(&live.device,44100,live.samples,0,live.music ? &live.stream : NULL))
        goto failed;
    live.active = 1;
    if ((tid || tid_len) && !live_bank(tid,tid_len)) goto failed;
    return 1;
failed:
    live_close();
    return 0;
}

/* Standalone audio hosts omit times.c. Retain one RNG slot across device
 * changes there too, and use the game's slot when hosted by app_start. */
static uint32_t standalone_seed = 1;
static uint32_t *live_seed = &standalone_seed;
void live_random_state(uint32_t *state)
{
    live_seed = state ? state : &standalone_seed;
}

static int next_random(void)
{
    return (int)watcom_random15(live_seed);
}

void live_background(void)
{
    live.device.background = 1;
}

void live_variant_hz(int id, int index, int hz)
{
    if (!live.active || id<0 || id>=GROUPS || index<0 || index>=live.variants[id]) return;
    audio_play(&live.device.mixer,&live.effects[id][index],0,0,0,hz);
}
void live_variant(int id, int index) { live_variant_hz(id,index,0); }

void live_event(int kind, int id)
{
    if (!live.active) return;
    AudioMixer *m = &live.device.mixer;
    switch (kind) {
    case RACE_STOP:
        for (int i=0; i<SOUND_SLOTS; ++i) audio_stop(m,i);
        live.engine = -1;
        break;
    case RACE_SOUND:
        if (id>=0 && id<GROUPS && live.variants[id]) {
            int choice = next_random()%live.variants[id];
            (void)next_random(); /* 00417528 advances twice. */
            live_variant(id,choice);
        }
        break;
    case RACE_ENGINE:
        if (id>=0 && id<GROUPS && live.variants[id]) {
            if (live.engine>=0) audio_stop(m,live.engine);
            live.engine = audio_play(m,&live.effects[id][0],1,0,0,0);
        }
        break;
    case RACE_FREQUENCY:
        /* Race.event has no return channel for RACE_ENGINE. Retain the real slot. */
        if (live.engine>=0) audio_frequency(m,live.engine,id);
        break;
    }
}

void live_render(int16_t *stereo, size_t frames)
{
    if (!stereo) return;
    if (live.active) sound_render(&live.device,stereo,frames);
    else memset(stereo,0,frames*2*sizeof *stereo);
}
