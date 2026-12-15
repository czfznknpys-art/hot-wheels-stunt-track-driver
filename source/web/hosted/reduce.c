#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "jam.c"
int main(void){
    uint32_t header[4], packet[4];
    uint8_t raw[200000],pixels[96000],out[96000];
    if(fread(header,16,1,stdin)!=1)return 1;
    unsigned w=header[1],h=header[2];
    if(w<320||w>400||h!=240)return 2;
    fwrite(header,16,1,stdout);
    unsigned count=0;
    while(fread(packet,16,1,stdin)==1){
        unsigned length=packet[2]-16;
        if(length>sizeof raw||fread(raw,1,length,stdin)!=length)return 3;
        if(packet[0]){
            fwrite(packet,16,1,stdout);
            fwrite(raw,1,length,stdout);
            continue;
        }
        if(packet[1]!=1||!decode(raw,length,pixels,NULL,w*h,1))return 4;
        unsigned n=0;
        for(unsigned y=1;y<h;y+=3)
            for(unsigned x=0;x<w;x+=3)
                out[n++]=pixels[y*w+x+(x+1<w)];
        packet[1]=0x33424557u;
        packet[2]=16+n;
        fwrite(packet,16,1,stdout);
        fwrite(out,1,n,stdout);
        count++;
    }
    return count!=header[3]||ferror(stdout);
}
