#include "app.h"
#include "bridge.h"
#include <string.h>

static App a;
static uint32_t screen[960*544];
static int16_t audio[3200];
static unsigned action;
int game_pitch_ready(void);
void pick_piece(const App *,int,int);

int web_open(const char *root){return app_start(&a,root,1);}
static unsigned tap(int x,int y){
    int back=x<107 && y>358,go=x>528 && y>358;
    switch(a.page){
    case TITLE:
        if(x>445)a.choice=y<193?1:y<350?2:0;
        else if(back || (x>=107 && x<208 && y>=409 && y<464))a.choice=3;
        else if(y<380)a.choice=0;
        else return 0;
        return UI_OK;
    case PRIX:return back?UI_BACK:UI_OK;
    case TRACKS:
        if(back)return UI_BACK;
        if(go)return UI_OK;
        if(y<135 && x>230 && x<310)return UI_TRIANGLE;
        if(x>=104 && x<530 && y>=155 && y<386){
            int i=(x-104)/142+(y>=270?3:0);
            if(a.available[i]){a.choice=i;a.course=i+1;return UI_OK;}
        }
        break;
    case CARS:
        if(back)return UI_BACK;
        if(go || (x<310 && y<357))return UI_OK;
        if(x>306 && y<401){
            int best=55*55;
            for(int i=0;i<12;i++){
                int dx=x-a.wheel[i].x,dy=y-a.wheel[i].y,d=dx*dx+dy*dy;
                if(d<best && a.wheel[i].enabled){a.choice=i;a.car=a.wheel[i].model;best=d;}
            }
        }
        break;
    case SLOTS:
        if(back)return UI_BACK;
        if(go)return UI_OK;
        if(x>100 && x<540 && y>=112 && y<=448){
            a.slot=a.choice=(x>=320)+2*(y>=278);
            return UI_OK;
        }
        break;
    case EDITOR:
        if(y>=428)return (unsigned[]){UI_BACK,UI_OK,UI_SQUARE,UI_START}[x/160];
        if(y<250)pick_piece(&a,x,y);
        break;
    case PAUSED:
        if(y>=208 && y<337){a.choice=(y-208)/43;return UI_OK;}
        break;
    case OUTRO:case CREDITS:case RESULT:case INTRO:case VICTORY:return UI_OK;
    default:break;
    }
    return 0;
}

unsigned web_tick(unsigned held,unsigned pressed,int x,int y,int restart){
    if(x>=0 && x<640 && y>=0 && y<480)pressed=tap(x,y);
    if(a.page==TITLE && (pressed&(UI_UP|UI_LEFT|UI_DOWN|UI_RIGHT|UI_L|UI_R))){
        a.choice=(a.choice+((pressed&(UI_UP|UI_LEFT|UI_L))?3:1))%4;
        pressed=0;
    }
    if(a.page==DRIVING && ((pressed&UI_BACK) || restart))pressed=UI_START;
    if(a.page==PAUSED && restart){a.choice=1;pressed=UI_OK;}
    if(a.page==EDITOR && (pressed&UI_SELECT))pressed=UI_SQUARE;
    /* Touch flip buttons use the original pitch axis only while airborne.
       Releasing the takeoff pedal arms pitch on the next input sample. */
    if(a.page==DRIVING && !a.launching && a.info[12]>0 && (held&12288)){
        held&=~(UI_UP|UI_DOWN|UI_OK|UI_SQUARE);
        if(game_pitch_ready())held|=(held&4096)?UI_DOWN:UI_UP;
    }
    app_tick(&a,held,pressed,screen);
    if(restart && a.page==PAUSED){a.choice=1;app_tick(&a,0,UI_OK,screen);}
    app_mix(&a,audio);
    action=a.page|(a.choice<<8)|(a.course<<16);
    if(a.page==DRIVING && !a.launching && a.info[12]>1)action|=1<<24;
    if(app_samples(&a)==800)action|=1<<25;
    return action;
}
void *web_pixels(void){return screen+2*960+120;}
void *web_audio(void){return audio;}
