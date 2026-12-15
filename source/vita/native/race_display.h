#pragma once
#include <stdint.h>
#include <string.h>

/* Read only cached RAM. Never use the display buffer as a texture. */
static void copy_race(uint32_t *dst,const uint32_t *src,int hardware){
    uint32_t line[960] __attribute__((aligned(64)));
    for(int y=0;y<272;y++,src+=480){
        if(hardware){
            memcpy(dst+y*512,src,480*sizeof *src);
        }else{
            for(int x=0;x<480;x++)line[2*x]=line[2*x+1]=src[x];
            memcpy(dst+y*1920,line,sizeof line);
            memcpy(dst+y*1920+960,line,sizeof line);
        }
    }
}
