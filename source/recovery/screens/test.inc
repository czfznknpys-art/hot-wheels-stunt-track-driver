#include "screens.c"
#include <assert.h>
static unsigned calls, tick;
static uint32_t now(void) { return tick; }
static uint32_t slow(void) { return tick += 330; }
static void count(void) { calls++; }
static void change(uint32_t id, int state, uint32_t at) {
    assert(id == 4 && state == (calls == 0) && at == 100);
    calls++;
}
static void glyph(int x, int y, int color, unsigned c) {
    assert(x >= 0 && y == 472 && color == 15 && c);
}
static void save_times(const void *data, size_t len) {
    assert(((int *)data)[122] == 70 && len == 480);
    calls++;
}
static void *load(const char *name) {
    const char *names[] = {"data\\spark.asp","data\\bolt.asp","data\\stuff.asp","data\\menu320.asp"};
    assert(calls < 4 && !strcmp(name, names[calls]));
    return (void *)names[calls++];
}
int main(void) {
    ActionReplay r = {0};
    KeyChange seq[] = {{4,1,10},{4,0,0},{5,1,50}};
    tick = 90;
    begin_changes(&r, seq, 3, now);
    play_changes(&r, now, change);
    assert(calls == 0);
    tick = 100;
    play_changes(&r, now, change);
    int consumed;
    stop_changes(&r,&consumed);
    assert(consumed == 2 && calls == 2);
    calls = 0;
    ScreenRun run = {.display=1};
    run_catchup(&run,slow,count,count,count,count);
    assert(calls == 9 && run.frames == 1);
    calls = 0;
    ScreenArt a;
    load_effects(&a,1,1,load);
    assert(calls == 4 && !a.hand && !a.menu);
    TimesDebug t = {.track=12,.seconds=70,.next={1,1},.down=1};
    t.set[1]=(Button){1,1};
    tune_times(&t,glyph,save_times);
    assert(calls == 5 && t.track == 0 && t.seconds == 68);
    WheelEntry cars[]={{.car=9},{.car=7,.active=1}};
    assert(first_car(cars,2)==7);
    WheelScreen s = {.wheel=cars,.count=2,.pending=1,.duration=100,.selected=0,
        .objects=count,.overlay=count,.release=count,.save=count,.finish=count,.now=now};
    cars[1].active=0;
    assert(first_car(cars,2)==1);
    show_wheel(&s,6);
    assert(calls == 10 && first_car(cars,2)==9 && s.selected==-1);
    puts("Replay, catch-up, resource paths, times and unlock checks passed");
}
