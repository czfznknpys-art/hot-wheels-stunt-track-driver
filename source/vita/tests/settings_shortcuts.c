#include "app.h"
#include "settings.h"
#include <assert.h>
uint32_t canvas[640*480];
int next_difficulty;
void sound_levels(unsigned a,unsigned b,unsigned c){(void)a;(void)b;(void)c;}
void text_at(const char *s,int x,int y,int size,uint32_t color){
    (void)s;(void)x;(void)y;(void)size;(void)color;
}
int main(void){
    for(int i=TITLE;i<=OUTRO;i++){
        assert(settings_shortcut(UI_START,0,i)==UI_L);
        assert(settings_shortcut(UI_SELECT,0,i)==UI_R);
        assert(settings_shortcut(UI_START|UI_SELECT,0,i)==UI_L);
        assert(!settings_shortcut(0,0,i));
    }
    assert(!settings_shortcut(UI_START,1,DRIVING));
    assert(!settings_shortcut(UI_START,1,EDITOR));
    assert(!settings_shortcut(UI_START,1,PAUSED));
    config=defaults;
    canvas[0]=42;
    settings_input(settings_shortcut(UI_SELECT,0,TITLE));
    assert(editing && row==BUTTON_ROW);
    settings_input(UI_RIGHT);
    assert(edit.binding[0]!=config.binding[0]);
    settings_input(settings_shortcut(UI_START,0,TITLE));
    assert(editing && row==0 && edit.binding[0]!=config.binding[0]);
    settings_input(UI_BACK);
    assert(!editing && canvas[0]==42 && config.binding[0]==defaults.binding[0]);
    settings_input(settings_shortcut(UI_START,0,DRIVING));
    assert(editing && row==0);
    settings_input(settings_shortcut(UI_SELECT,0,DRIVING));
    assert(row==BUTTON_ROW);
    settings_input(UI_BACK);
    puts("PASS: physical shortcuts, page switching, cancel and alternate actions");
}
