#ifndef STUNT_AUDIO_SETUP_H
#define STUNT_AUDIO_SETUP_H
#include "../stream/stream.h"

/* Lock returns a possibly wrapped span. Both lengths are in PCM bytes. */
typedef struct {
    void *first, *second;
    uint32_t first_size, second_size;
} AudioLock;

typedef struct {
    void *ctx;
    void (*release)(void *,void *);
    void *(*create)(void *,uint32_t flags,uint32_t bytes,const uint8_t *format);
    void (*rewind)(void *,void *);
    int (*lock)(void *,void *,uint32_t bytes,AudioLock *);
    void (*unlock)(void *,void *,const AudioLock *);
} AudioSetup;

/* The stream buffer already exists. Zero SoundStream before its first use.
   The bank owns each newly returned buffer, even after a failed lock. */
int audio_open_buffer(AudioSetup *,void *,SoundStream *,const uint8_t *,size_t);
int audio_bank_buffers(AudioSetup *,void **slots,const uint8_t *,size_t,uint32_t first,uint32_t count);
#endif
