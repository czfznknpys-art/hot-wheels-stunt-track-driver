/* Host check using the Vita menu, with the original disc art. */
#include "menu_touch.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static App game;
static uint32_t door[640*480];
int main(int argc,char **argv){
    assert(argc>=2 && app_start(&game,argv[1],1));
    game.page=TITLE;
    assert(SETTINGS_Y+2*TITLE_STEP+SETTINGS_H<DOOR_TOP);
    for(int i=0;i<3;i++){
        int y=SETTINGS_Y+i*TITLE_STEP;
        assert(menu_tap(&game,SETTINGS_X+4,y+5)==(i==0?UI_SQUARE:i==1?UI_SELECT:UI_OK));
        assert(game.choice==title_order[3+i]);
        assert(!menu_tap(&game,SETTINGS_X+4,y+SETTINGS_H+1));
    }
    for(int y=DOOR_TOP;y<480;y++)for(int x=0;x<DOOR_RIGHT;x++){
        assert(menu_tap(&game,x,y)==UI_OK && game.choice==4);
    }
    assert(title_move(3,1,0)==4 && title_move(4,1,0)==1);
    for(int choice=0;choice<TITLE_COUNT;choice++){
        assert(background("HWTITLE") && sprite("EXIT",choice==4,DOOR_X,DOOR_Y));
        memcpy(door,canvas,sizeof door);
        game.choice=choice;draw_menu(&game);
        for(int y=DOOR_TOP;y<480;y++)
            assert(!memcmp(door+640*y,canvas+640*y,DOOR_RIGHT*sizeof(uint32_t)));
        if(argc>2 && choice==1){
            FILE *f=fopen(argv[2],"wb");assert(f);
            fprintf(f,"P6\n960 544\n255\n");
            for(int y=0;y<544;y++)for(int x=0;x<960;x++)
                fwrite(&canvas[(y*15/17)*640+x*2/3],1,3,f);
            fclose(f);
        }
    }
    static uint32_t screen[960*544];
    unsigned key=menu_tap(&game,30,SETTINGS_Y+10);
    assert(key==UI_SQUARE && app_tick(&game,key,key,screen) && trophy_shelf_open());
    key=menu_tap(&game,DOOR_X,DOOR_Y);
    assert(key==UI_BACK && app_tick(&game,key,key,screen) && !trophy_shelf_open());
    game.choice=TITLE_TROPHIES;
    assert(app_tick(&game,UI_OK,UI_OK,screen) && trophy_shelf_open());
    assert(app_tick(&game,UI_BACK,UI_BACK,screen) && !trophy_shelf_open());
    key=menu_tap(&game,DOOR_X,DOOR_Y);
    assert(!app_tick(&game,key,key,screen) && game.page==QUIT);
    app_close();puts("PASS: door pixels, taps and menu navigation");
}
