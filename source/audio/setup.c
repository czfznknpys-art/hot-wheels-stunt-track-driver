#include "setup.h"
#include <stdlib.h>
#include <string.h>

/* DirectSound expects little-endian bytes. A ring-buffer split can even
   occur between the two bytes of a decoded sample. RIFF is already LE. */
static void copy_span(void *dst,const void *src,uint32_t start,uint32_t size,int decoded)
{
    const uint16_t one = 1;
    if (!size) return;
    if (!decoded || *(const unsigned char *)&one) {
        memcpy(dst,(const uint8_t *)src+start,size);
        return;
    }
    const int16_t *samples = src;
    uint8_t *out = dst;
    for (uint32_t i=0; i<size; ++i) {
        uint32_t at = start+i;
        out[i] = (uint8_t)((uint16_t)samples[at/2] >> (8*(at%2)));
    }
}

static void upload(AudioSetup *device,void *buffer,const void *pcm,uint32_t bytes,int decoded)
{
    AudioLock span = {0};
    if (!device->lock(device->ctx,buffer,bytes,&span)) return;
    if (span.first_size<=bytes && span.second_size<=bytes-span.first_size &&
        (!span.first_size || span.first) && (!span.second_size || span.second)) {
        copy_span(span.first,pcm,0,span.first_size,decoded);
        copy_span(span.second,pcm,span.first_size,span.second_size,decoded);
    }
    device->unlock(device->ctx,buffer,&span);
}

int audio_open_buffer(AudioSetup *device,void *buffer,SoundStream *stream,
                      const uint8_t *data,size_t size)
{
    AudioClip clip;
    if (!buffer || !audio_open(data,size,&clip) || !clip.packed || !clip.size) return -1;
    device->rewind(device->ctx,buffer);
    stream->source = clip;
    stream->total = (uint32_t)clip.size;
    stream->enabled = stream->ready = 1;
    /* The original clears the entire staging area only on short tracks. */
    stream_restart(stream);
    upload(device,buffer,stream->pcm,sizeof stream->pcm,1);
    return 0; /* Original single stream slot. */
}

int audio_bank_buffers(AudioSetup *device,void **slots,const uint8_t *data,size_t size,
                       uint32_t first,uint32_t count)
{
    uint32_t entries = audio_bank_count(data,size);
    if (!entries || first>entries || count>entries-first) return 0;
    for (uint32_t i=0; i<count; ++i) {
        if (slots[i]) {
            device->release(device->ctx,slots[i]);
            slots[i] = NULL;
        }
        AudioClip clip;
        if (!audio_bank_clip(data,size,first+i,&clip) || !clip.size) return 0;
        /* The 16-byte PCM fmt chunk starts 24 bytes before the payload.
           0xe8 requests static storage and frequency, pan and volume controls. */
        uint32_t bytes = (uint32_t)clip.size;
        if (clip.packed) {
            const uint8_t *length = clip.data-4;
            bytes = length[0] | length[1]<<8 | length[2]<<16 | (uint32_t)length[3]<<24;
        }
        slots[i] = device->create(device->ctx,0xe8,bytes,clip.data-24);
        if (!slots[i]) return 0;
        if (!clip.packed) {
            upload(device,slots[i],clip.data,bytes,0);
        } else {
            AudioState state = {0};
            /* 0041707a counts decoded samples as data length / 4.
               The untouched tail of the original allocation is silenced. */
            int16_t *pcm = calloc(1,bytes);
            if (!pcm) return 0;
            audio_decode(&state,clip.data,pcm,bytes/4);
            upload(device,slots[i],pcm,bytes,1);
            free(pcm);
        }
    }
    return 1;
}
