#include "bridge.h"
#include <stdio.h>
#include <assert.h>
static uint32_t pixels[960*544];
int main(int argc,char **argv){
    assert(argc==2);
    int status[15]={0};
    int16_t pcm[1600];
    assert(!race_begin(argv[1],0,1));
    for(int i=1;i<=12;i++){
        unsigned course=(i-1)%7+1;
        if(!race_begin(argv[1],course,i)){fprintf(stderr,"Open failed %d\n",i);return 1;}
        int result=1,sound=0;
        for(int tick=0;tick<12000 && result>0;tick++){
            int steer=tick>=50 && tick<55?RIGHT:0;
            result=race_advance(GAS|steer,16+(tick%3!=0));
            race_audio(pcm);
            for(int j=0;j<1600;j++)sound|=pcm[j];
            if(tick%120==0)race_frame(pixels,status);
        }
        race_frame(pixels,status);
        assert(!result && sound && status[6]>=status[7]-1 && status[8]>0);
        assert(pixels[960*2+120] && !pixels[0] && !pixels[960*543+959]);
        printf("car %02d course %u frame %d finish %d elapsed %d\n",i,course,status[6],status[7],status[8]);
    }
    race_close();
}
