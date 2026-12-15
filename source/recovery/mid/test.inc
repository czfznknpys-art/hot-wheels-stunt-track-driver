#include "mid.c"
#include <assert.h>

static uint32_t tick;
static int frames, audio, reads, cues[32], n;
static void count(void) { frames++; }
static void music(void) { audio++; }
static void empty(void) {}
static uint32_t now(void) { return tick += 60; }
static int sound(void) { return 7; }
static int read_frame(int frame,int mode) {
    assert(frame >= 0 && mode == 1);
    reads++;
    return 1;
}
static void cue(int id) { cues[n++] = id; }
int main(void) {
    Race r = {.crashed=1,.missed=1,.frame=2,.mode=1,.pitch_drift=3};
    const int track[3][12]={{[5]=400},{[6]=15}};
    SequenceHost h = {.now=now,.audio=music,.draw=count,.palette=empty,.reset=empty,
        .sound=sound,.read=read_frame,.track=track,.input=empty,.keys=empty,.engine=empty,.cue=cue};
    recover_crash(&r,&h);
    assert(frames==72 && reads==1 && audio==63);
    assert(r.elapsed_ms==61*33+100+450+1000 && !r.crashed && !r.missed);
    assert(r.pitch==183 && !strcmp(r.message,"Adding Time"));
    Countdown c={0};
    r.keys=2;
    run_countdown(&r,&c,&h);
    assert(r.gear==-1 && c.step==7 && !c.state && c.sprite==26);
    const int expected[]={30,20,20,20,23,21};
    assert(n==6 && !memcmp(cues,expected,sizeof expected));
    r.demo=1;
    recover_crash(&r,&h);
    assert(r.expired);
    int err=0;
    assert(parse_stream_mode("w+b",0,&err)==67);
    assert(parse_stream_mode("At+",512,&err)==131);
    assert(!parse_stream_mode("x",0,&err) && err==9);
    puts("Crash recovery, demo exit, countdown, early throttle and stream modes passed");
}
