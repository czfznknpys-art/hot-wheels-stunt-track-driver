#include "audio.h"
#include <string.h>

static uint32_t le32(const uint8_t *p)
{
    return p[0] | p[1]<<8 | p[2]<<16 | (uint32_t)p[3]<<24;
}

int audio_open(const uint8_t *p, size_t n, AudioClip *out)
{
    if (!p || !out || n < 44 || memcmp(p+8,"WAVEfmt ",8) || le32(p+16)!=16 ||
        le32(p+20)!=0x10001 || memcmp(p+36,"data",4))
        return 0;
    int packed = !memcmp(p,"SLAG",4);
    if (!packed && memcmp(p,"RIFF",4)) return 0;
    uint32_t bits = le32(p+32)>>16, rate = le32(p+24), size = le32(p+40);
    if ((bits!=16 && (bits!=8 || packed)) || !rate || size%(bits/8)) return 0;
    /* SLAG retains the decoded WAVE length even for an odd final sample. */
    if (packed) size /= 4;
    if (size > n-44) return 0;
    *out = (AudioClip){p+44, size, rate, bits, packed, {0}};
    return 1;
}

uint32_t audio_bank_count(const uint8_t *p, size_t n)
{
    if (!p || n < 128) return 0;
    uint32_t count = le32(p+124);
    return count <= (n-128)/4 ? count : 0;
}

int audio_bank_clip(const uint8_t *p, size_t n, uint32_t i, AudioClip *out)
{
    if (i >= audio_bank_count(p,n)) return 0;
    size_t at = le32(p+128+(size_t)i*4);
    if (at > n-32 || memcmp(p+at,"TR",2)) return 0;
    size_t len = le32(p+at+28);
    if (len > n-at-32 || !audio_open(p+at+32,len,out)) return 0;
    memcpy(out->name,p+at+16,12);
    return 1;
}

static int clamp(int x,int lo,int hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

void audio_decode(AudioState *s, const uint8_t *p, int16_t *pcm, size_t samples)
{
    static const int change[] = {-1,-1,-1,-1,2,4,6,8};
    static const int step[] = {
        7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,
        73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,
        408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,
        1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,
        7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,
        22385,24623,27086,29794,32767
    };
    for (size_t i=0; i<samples; ++i) {
        int code = i&1 ? p[i/2]&15 : p[i/2]>>4;
        int q = step[s->index];
        int d = q>>3;
        if (code&4) d += q;
        if (code&2) d += q>>1;
        if (code&1) d += q>>2;
        s->predictor = clamp(s->predictor + (code&8 ? -d : d),-32768,32767);
        s->index = clamp(s->index + change[code&7],0,88);
        pcm[i] = (int16_t)s->predictor;
    }
}

size_t audio_read(AudioClip *clip, AudioState *s, int16_t *pcm, size_t capacity)
{
    if (!clip->packed) return 0;
    size_t n = clip->size < capacity/2 ? clip->size : capacity/2;
    audio_decode(s,clip->data,pcm,n*2);
    clip->data += n;
    clip->size -= n;
    return n*2;
}

static int valid(AudioMixer *m, int i)
{
    return m->enabled && i >= 0 && i < m->count;
}

static int occupied(AudioMixer *m, int i)
{
    return valid(m,i) && m->slots[i].occupied;
}

int audio_playing(AudioMixer *m, int i)
{
    return occupied(m,i) && m->playing(m->ctx,i);
}

int audio_release(AudioMixer *m, int i)
{
    if (!valid(m,i)) return 0;
    if (m->slots[i].occupied) {
        m->release(m->ctx,i);
        m->slots[i].occupied = 0;
    }
    return 1;
}

int audio_available(AudioMixer *m)
{
    if (!m->enabled) return -1;
    for (int i=0; i<m->count; ++i) {
        if (audio_playing(m,i) || i==m->reserved) continue;
        audio_release(m,i);
        return i;
    }
    return -1;
}

int audio_duplicate(AudioMixer *m, int sample, int i)
{
    if (!valid(m,i) || !m->duplicate(m->ctx,i,sample)) return 0;
    m->slots[i].occupied = 1;
    return 1;
}

int audio_prepare(AudioMixer *m, int sample)
{
    if (sample < 0 || sample > m->max_sample) return -1;
    int i = audio_available(m);
    return audio_duplicate(m,sample,i) ? i : -1;
}

int audio_start(AudioMixer *m, int i, int background, int loop)
{
    if (!valid(m,i)) return 0;
    if (m->slots[i].occupied) {
        if (!m->play(m->ctx,i,loop!=0)) return 0;
        if (!background) m->last_channel = i;
    }
    return 1;
}

int audio_play_sample(AudioMixer *m, int sample, int loop)
{
    if (!m->enabled) return 0;
    int i = audio_prepare(m,sample);
    return audio_start(m,i,0,loop) ? i : -1;
}

void audio_frequency(AudioMixer *m, int i, int value)
{
    if (occupied(m,i)) m->frequency(m->ctx,i,value);
}

void audio_pan(AudioMixer *m, int i, int value)
{
    if (occupied(m,i)) m->pan(m->ctx,i,value);
}

void audio_volume(AudioMixer *m, int i, int value)
{
    if (occupied(m,i)) m->volume(m->ctx,i,value);
}

void audio_stop(AudioMixer *m, int i)
{
    if (occupied(m,i)) m->stop(m->ctx,i);
}

int audio_play(AudioMixer *m, AudioEffect *fx, int loop, int volume, int pan, int frequency)
{
    if (!m->enabled || !m->master) return 0;
    /* The original computes the signed 32-bit gain before dispatch. */
    uint32_t adjusted = (uint32_t)volume + ((uint32_t)m->master - 100u)*40u;
    int gain = adjusted <= INT32_MAX ? (int)adjusted : -1 - (int)(UINT32_MAX-adjusted);
    int i = audio_play_sample(m,fx->sample,loop);
    fx->channel = i;
    if (i >= 0) {
        audio_frequency(m,i,frequency);
        audio_pan(m,i,pan);
        audio_volume(m,i,gain);
        m->slots[i].ttl = 60;
    }
    return i;
}
