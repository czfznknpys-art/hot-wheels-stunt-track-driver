/* Compare the full-screen intro to the original decoder output. */
#include "app.h"
#include <assert.h>
#include <stdio.h>
static App game;
static uint32_t frame[960*544+1];
int main(int argc,char **argv){
    assert(argc>=2 && app_start(&game,argv[1],1) && game.page==INTRO);
    frame[960*544]=0x12345678;
    for(unsigned tick=0;tick<=600;tick++){
        assert(app_tick(&game,0,0,frame) && game.page==INTRO);
        assert(frame[960*544]==0x12345678);
        if(tick%30)continue;
        assert(film_tick(tick));
        for(int y=0;y<544;y++){
            int sy=20+y*196/544;
            for(int x=0;x<960;x++)
                assert(frame[y*960+x]==canvas[sy*1280+(x/3)*2]);
        }
        if(tick==420 && argc>2){
            FILE *out=fopen(argv[2],"wb");assert(out);
            fprintf(out,"P6\n960 544\n255\n");
            for(int i=0;i<960*544;i++)fwrite(frame+i,1,3,out);
            fclose(out);
        }
    }
    assert(app_tick(&game,UI_OK,UI_OK,frame) && game.page==TITLE);
    app_close();puts("PASS: 21 full intro frames, buffer guard and skip to title");
}
