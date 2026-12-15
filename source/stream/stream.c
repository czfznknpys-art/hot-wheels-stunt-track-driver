#include "stream.h"
#include <math.h>
#include <string.h>

int stream_probe(const uint8_t *bytes, size_t size, AudioClip *clip)
{
    if (!audio_open(bytes,size,clip) || !clip->packed) return -1;
    return (int)clip->size;
}

int stream_load(SoundStream *s, const uint8_t *bytes, size_t size)
{
    AudioClip clip;
    return stream_probe(bytes,size,&clip) > 0 && stream_open(s,&clip);
}

void stream_restart(SoundStream *s)
{
    if (!s->enabled) return;
    s->playing = s->active = s->consumed = 0;
    if (!s->total) return;
    s->cursor = 0;
    s->stop_at = 2*STREAM_HALF;
    s->state = (AudioState){0};
    s->long_track = s->total > STREAM_BLOCK;
    if (!s->long_track) memset(s->pcm,0,sizeof s->pcm);
    size_t n = s->long_track ? STREAM_BLOCK : s->total;
    audio_decode(&s->state,s->source.data,s->pcm,n*2);
    s->consumed = STREAM_BLOCK;
    s->active = 1;
    s->phase = s->long_track ? 3 : 4;
}

int stream_open(SoundStream *s, const AudioClip *clip)
{
    if (!clip->packed || !clip->data || !clip->size || !clip->rate ||
        clip->size > UINT32_MAX || clip->bits != 16) return 0;
    AudioClip source = *clip;
    memset(s,0,sizeof *s);
    s->enabled = s->ready = 1;
    s->source = source;
    s->total = (uint32_t)source.size;
    stream_restart(s);
    return 1;
}

void stream_stop(SoundStream *s)
{
    if (s->active) s->active = s->playing = 0;
}

void stream_release(SoundStream *s)
{
    s->ready = s->playing = s->active = 0;
}

static void start(SoundStream *s, int loop)
{
    if (!s->ready || !s->enabled || s->playing) return;
    s->loop = loop;
    s->playing = 1;
}

void stream_loop(SoundStream *s)
{
    start(s,1);
}

void stream_once(SoundStream *s)
{
    start(s,0);
}

int stream_service(SoundStream *s, uint32_t cursor)
{
    if (!s->enabled) return 0;
    if (s->active != 1) return s->active;
    if (s->phase == 3) {
        stream_loop(s);
        s->phase = 1;
    } else if (s->phase == 4) {
        s->active = s->phase = 0;
        stream_once(s);
    } else if (s->phase == (cursor < STREAM_HALF)) {
        if (s->consumed >= s->total && cursor >= s->stop_at) {
            stream_stop(s);
            return 0;
        }
        uint32_t base = s->phase * STREAM_HALF;
        int16_t *dst = s->pcm + base/2;
        uint32_t n = s->total - s->consumed;
        if (n <= STREAM_BLOCK) {
            memset(dst,0,STREAM_HALF);
            /* The executable adds compressed bytes to a PCM cursor here. */
            s->stop_at = base + n;
        } else n = STREAM_BLOCK;
        audio_decode(&s->state,s->source.data+s->consumed,dst,n*2);
        s->consumed += n;
        s->phase ^= 1;
    }
    return s->active;
}

/* Host implementation of the subset of DirectSound used by audio_play. */
static SoundVoice *voice(void *ctx, int i)
{
    return &((SoundDevice *)ctx)->voices[i];
}

static int playing(void *ctx, int i) { return voice(ctx,i)->playing; }
static void stop(void *ctx, int i) { voice(ctx,i)->playing = 0; }
static void release(void *ctx, int i) { *voice(ctx,i) = (SoundVoice){0}; }

static int duplicate(void *ctx, int i, int sample)
{
    SoundDevice *d = ctx;
    if (sample < 0 || sample > d->mixer.max_sample) return 0;
    const AudioClip *c = &d->bank[sample];
    if (!c->data || c->packed || !c->size || !c->rate ||
        (c->bits != 8 && c->bits != 16) || c->size % (c->bits/8)) return 0;
    if (c->size/(c->bits/8) > (UINT64_MAX-UINT32_MAX)/d->rate) return 0;
    *voice(ctx,i) = (SoundVoice){.clip=c,.frequency=c->rate,.left=1,.right=1};
    return 1;
}

static int play(void *ctx, int i, int loop)
{
    SoundVoice *v = voice(ctx,i);
    if (!v->clip) return 0;
    v->loop = loop;
    v->playing = 1;
    return 1;
}

static void frequency(void *ctx, int i, int hz)
{
    SoundVoice *v = voice(ctx,i);
    if (hz >= 0 && v->clip) v->frequency = hz ? (uint32_t)hz : v->clip->rate;
}

static double gain(int attenuation)
{
    return attenuation <= -10000 ? 0 : pow(10,attenuation/2000.0);
}

static void levels(SoundVoice *v)
{
    v->left = gain(v->volume - (v->pan > 0 ? v->pan : 0));
    v->right = gain(v->volume + (v->pan < 0 ? v->pan : 0));
}

static void pan(void *ctx, int i, int value)
{
    if (value < -10000 || value > 10000) return;
    voice(ctx,i)->pan = value;
    levels(voice(ctx,i));
}

static void volume(void *ctx, int i, int value)
{
    if (value < -10000 || value > 0) return;
    voice(ctx,i)->volume = value;
    levels(voice(ctx,i));
}

int sound_init(SoundDevice *d, uint32_t rate, const AudioClip *bank, int count, SoundStream *music)
{
    if (!rate || count < 0 || (count && !bank)) return 0;
    *d = (SoundDevice){.rate=rate,.bank=bank,.music=music};
    d->mixer = (AudioMixer){
        .enabled=1,.master=100,.reserved=-1,.max_sample=count-1,.count=SOUND_SLOTS,
        .slots=d->slots,.ctx=d,.playing=playing,.release=release,.duplicate=duplicate,
        .play=play,.frequency=frequency,.pan=pan,.volume=volume,.stop=stop,.last_channel=-1
    };
    return 1;
}

static int16_t saturate(double v)
{
    return v >= 32767 ? 32767 : v <= -32768 ? -32768 : (int16_t)v;
}

/* Reserve 6 dB before converting a background mix to signed PCM. If many
   effects still coincide, smoothly compress the top quarter of the range. */
static double background_level(double mix)
{
    double level = mix * 0.5;
    double excess = fabs(level) - 24576.0;
    if (excess <= 0) return level;
    double peak = 24576.0 + 8192.0 * excess / (8192.0 + excess);
    return level < 0 ? -peak : peak;
}

/* Keep user gains across bank changes. Only the mixer producer changes
   levels, while playback consumes previously mixed PCM. */
static double master_gain=1.0,music_gain=1.0,effects_gain=1.0;
void sound_levels(unsigned master,unsigned music,unsigned effects){
    master_gain=(master>100?100:master)/100.0;
    music_gain=(music>100?100:music)/100.0;
    effects_gain=(effects>100?100:effects)/100.0;
}

void sound_render(SoundDevice *d, int16_t *out, size_t frames)
{
    SoundStream *s = d->music;
    if (s && s->active && s->phase >= 3 && frames) {
        d->remainder = 0;
        d->music_sample = 0;
        stream_service(s,s->cursor);
    }
    while (frames--) {
        double l = 0, r = 0;
        if (s && s->playing) {
            l = r = s->pcm[s->cursor/2]*music_gain;
            d->remainder += s->source.rate;
            while (d->remainder >= d->rate && s->playing) {
                d->remainder -= d->rate;
                /* The original cursor may continue through a zero-filled tail.
                   Restart only the music at the last physical sample, retaining
                   the resampler fraction and all independently playing effects. */
                if (d->background && ++d->music_sample == 2ULL * s->source.size) {
                    stream_restart(s);
                    stream_service(s,0);
                    d->music_sample = 0;
                    continue;
                }
                s->cursor += 2;
                if (s->cursor == 2*STREAM_HALF) {
                    s->cursor = 0;
                    if (!s->loop) s->playing = 0;
                }
                if (s->active) stream_service(s,s->cursor);
            }
        }
        for (int i=0; i<SOUND_SLOTS; ++i) {
            SoundVoice *v = &d->voices[i];
            if (!v->playing) continue;
            const AudioClip *c = v->clip;
            size_t width = c->bits/8;
            const uint8_t *p = c->data + (v->phase/d->rate)*width;
            int sample = width == 1 ? (p[0]-128)*256 : (int16_t)(p[0]|p[1]<<8);
            l += sample*v->left*effects_gain;
            r += sample*v->right*effects_gain;
            v->phase += v->frequency;
            uint64_t end = c->size/width*(uint64_t)d->rate;
            if (v->phase >= end) {
                if (v->loop) v->phase %= end;
                else v->playing = v->phase = 0;
            }
        }
        if (d->background) {
            l = background_level(l);
            r = background_level(r);
        }
        *out++ = saturate(l*master_gain);
        *out++ = saturate(r*master_gain);
    }
}
