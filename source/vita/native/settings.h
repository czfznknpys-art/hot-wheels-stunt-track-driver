#include <string.h>
#include <stdio.h>
#include "viewport.h"
#include "difficulty.h"
#include "../../stream/stream.h"

int vita_wide=1;
typedef struct { uint8_t wide, binding[10],level,air,rear,volume[3],stick; } Settings;
static const Settings defaults={1,{1,2,3,4,1,0,5,6,2,0},LEVEL_MEDIUM,0,0,{10,10,10},0};
static Settings config,edit;
static const unsigned actions[]={0,UI_OK,UI_SQUARE,UI_LEFT,UI_RIGHT,UI_L,UI_R};
static const unsigned inputs[]={UI_UP,UI_DOWN,UI_LEFT,UI_RIGHT,UI_OK,UI_BACK,UI_L,UI_R,UI_SQUARE,UI_TRIANGLE};
static const char path[]="ux0:data/STUNT/SAVES/CONTROLS.VIT";
static unsigned row;
static int editing,failed;
static uint32_t saved_canvas[640*480];

enum { BUTTON_ROW=8, TOTAL_ROWS=18, SET_TOP=48, SET_STEP=32 };
static void apply_settings(void){
    vita_wide=config.wide;
    next_difficulty=config.level;
    sound_levels(config.volume[0]*10,config.volume[1]*10,config.volume[2]*10);
}

static void load_settings(void){
    config=defaults;
    apply_settings();
    FILE *f=fopen(path,"rb");
    if(!f)return;
    Settings tmp=defaults;
    size_t n=fread(&tmp,1,sizeof tmp,f);
    /* Older settings are prefixes. Leave new switches off and gains at unity. */
    int valid=((n>=11 && n<=14) || n==sizeof tmp) && !ferror(f) &&
              tmp.stick<=1 && tmp.rear<=1 && tmp.air<=1 && tmp.wide<=1 && tmp.level<=LEVEL_EASY;
    fclose(f);
    if(!valid)return;
    for(int i=0;i<10;i++)if(tmp.binding[i]>6)return;
    for(int i=0;i<3;i++)if(tmp.volume[i]>10)return;
    config=tmp;
    apply_settings();
}

static unsigned driving_keys(unsigned raw){
    unsigned keys=raw&UI_START;
    for(int i=0;i<10;i++)
        if(raw&inputs[i])keys|=actions[config.binding[i]];
    return keys;
}

/* Read physical shortcuts before touch adds synthetic START actions. */
static unsigned settings_shortcut(unsigned pressed,int left_trigger,enum Page page){
    if((pressed&UI_START) && left_trigger && !editing &&
       (page==DRIVING || page==PAUSED || page==EDITOR))return 0;
    if(pressed&UI_START)return UI_L;
    if(pressed&UI_SELECT)return UI_R;
    return 0;
}

static void settings_input(unsigned hit){
    if(!editing){
        row=(hit&UI_R)?BUTTON_ROW:0;
        editing=1;
        failed=0;
        edit=config;
        memcpy(saved_canvas,canvas,sizeof canvas);
        return;
    }
    if(hit&UI_L)row=0;
    if(hit&UI_R)row=BUTTON_ROW;
    if(hit&UI_UP)row=(row+TOTAL_ROWS-1)%TOTAL_ROWS;
    if(hit&UI_DOWN)row=(row+1)%TOTAL_ROWS;
    if(hit&(UI_LEFT|UI_RIGHT)){
        if(!row)edit.wide^=1;
        else if(row==1)edit.level=(edit.level+((hit&UI_LEFT)?1:2))%3;
        else if(row==2)edit.air^=1;
        else if(row==3)edit.rear^=1;
        else if(row==4)edit.stick^=1;
        else if(row<BUTTON_ROW){
            uint8_t *level=&edit.volume[row-5];
            if(hit&UI_LEFT){if(*level)(*level)--;}
            else if(*level<10)(*level)++;
        }else{
            unsigned i=row-BUTTON_ROW;
            edit.binding[i]=(edit.binding[i]+((hit&UI_LEFT)?6:1))%7;
        }
    }
    if(hit&UI_TRIANGLE)edit=defaults;
    if(hit&UI_OK){
        FILE *f=fopen(path,"wb");
        if(!f){failed=1;return;}
        int ok=fwrite(&edit,sizeof edit,1,f)==1;
        if(fclose(f)!=0 || !ok){failed=1;return;}
        config=edit;
        apply_settings();
        editing=0;
    }else if(hit&(UI_SELECT|UI_BACK))editing=0;
    if(!editing)memcpy(canvas,saved_canvas,sizeof canvas);
}

static unsigned settings_tap(int x,int y){
    if(y<SET_TOP)return x<320?UI_L:UI_R;
    unsigned first=row<BUTTON_ROW?0:BUTTON_ROW;
    unsigned pos=(y-SET_TOP)/SET_STEP;
    if(pos<(first?10u:BUTTON_ROW)){
        row=first+pos;
        return x<320?UI_LEFT:UI_RIGHT;
    }
    if(y>=430)return x<320?UI_OK:UI_BACK;
    if(y>=402 && x>370)return UI_TRIANGLE;
    return 0;
}

static void settings_draw(uint32_t *dst){
    static const char *names[]={"DISPLAY","DIFFICULTY","AIR TOUCH","REAR CURSOR","AIR STICK",
        "MASTER VOLUME","MUSIC VOLUME","EFFECTS VOLUME",
        "D PAD UP","D PAD DOWN","D PAD LEFT","D PAD RIGHT","CROSS","CIRCLE","L","R","SQUARE","TRIANGLE"};
    static const char *labels[]={"OFF","GAS / PITCH","BRAKE / PITCH","STEER LEFT","STEER RIGHT","ROLL LEFT","ROLL RIGHT"};
    static const char *hints[]={"LEFT / RIGHT TO CHANGE SCREEN SIZE",
        "APPLIES AT THE NEXT RACE OR RESTART",
        "REAR PAD   UP FRONT   DOWN BACK   L/R ROLL",
        "REAR PAD   SLIDE TO MOVE   TAP TO CLICK",
        "RIGHT STICK   UP FRONT   DOWN BACK   L/R ROLL"};
    unsigned first=row<BUTTON_ROW?0:BUTTON_ROW;
    unsigned end=first?TOTAL_ROWS:BUTTON_ROW;
    const unsigned gold=0xff26e9ff,white=0xffffffff;
    for(int i=0;i<640*480;i++)canvas[i]=0xff261708;
    text_at("L   SETTINGS",160,24,3,first?white:gold);
    text_at("R   CONTROLS",480,24,3,first?gold:white);
    for(unsigned i=first;i<end;i++){
        int y=SET_TOP+SET_STEP/2+SET_STEP*(i-first);
        if(row==i)for(int j=(y-14)*640+40;j<(y+14)*640+40;j+=640)
            for(int x=0;x<560;x++)canvas[j+x]=0xff973c19;
        unsigned ink=row==i?gold:white;
        char percent[8];
        const char *value;
        if(i==0)value=edit.wide?"FULL SCREEN":"ORIGINAL";
        else if(i==1)value=level_name(edit.level);
        else if(i==2)value=edit.air?"ON":"OFF";
        else if(i==3)value=edit.rear?"ON":"OFF";
        else if(i==4)value=edit.stick?"ON":"OFF";
        else if(i<BUTTON_ROW){
            snprintf(percent,sizeof percent,"%u%%",10u*edit.volume[i-5]);
            value=percent;
        }else value=labels[edit.binding[i-BUTTON_ROW]];
        text_at(names[i],164,y,2,ink);
        text_at(value,460,y,2,ink);
    }
    if(!first)text_at(edit.level==LEVEL_EASY?"NEXT RACE   35% MORE TIME":
            edit.level==LEVEL_MEDIUM?"NEXT RACE   10% MORE TIME":"NEXT RACE   ORIGINAL RULES",320,337,2,white);
    text_at(row<5?hints[row]:first?"REMAP DRIVING BUTTONS":"0% MUTES   100% ORIGINAL LEVEL",320,388,2,white);
    text_at(failed?"SAVE FAILED":"LEFT / RIGHT CHANGE    TRIANGLE RESET",320,414,2,gold);
    text_at("CROSS SAVE    CIRCLE CANCEL",320,447,2,white);
    for(int y=0;y<544;y++)for(int x=0;x<960;x++)
        dst[y*960+x]=canvas[y*15/17*640+x*2/3];
}
