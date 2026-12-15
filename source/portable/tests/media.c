/* Test-only replay with periodic framebuffer hashes and continuous audio hashes. */
#include "app.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <inttypes.h>
static uint32_t tick, image_hash=2166136261u, pcm_hash=2166136261u;
static FILE *out;
static int capture_tick(App *app, unsigned held, unsigned pressed, uint32_t *fb){
    int result=app_tick(app,held,pressed,fb);
    if((tick%60)==0)
        for(unsigned i=0;i<960*544;++i) image_hash=(image_hash^fb[i])*16777619u;
    return result;
}
static void capture_mix(App *app,int16_t *pcm){
    app_mix(app,pcm);
    for(unsigned i=0;i<2*app_samples(app);++i) pcm_hash=(pcm_hash^(uint16_t)pcm[i])*16777619u;
    if(!out){
        out=fopen("MEDIA.TSV","w");
        if(!out)abort();
    }
    fprintf(out,"%" PRIu32 "\t%08" PRIx32 "\t%08" PRIx32 "\n",tick++,image_hash,pcm_hash);
    if(fflush(out)!=0)abort();
}
#define app_tick capture_tick
#define app_mix capture_mix
#include "../../vita/tests/replay.c"
