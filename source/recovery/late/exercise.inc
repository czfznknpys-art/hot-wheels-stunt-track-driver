#include "late.c"
#include <assert.h>

static unsigned held, closed, released, called;
static Thread *local;
static void lock(void) {assert(!held++);}
static void unlock(void) {assert(held-- == 1);}
static uint32_t current(void) { return 15; }
static void close_handle(uint32_t h) {closed = h;}
static void release_handle(uint32_t h) {released = h;}
static void wait_handle(uint32_t h) {assert(h); ++called;}
static void set(unsigned n, Thread *t) {assert(n == 1); local = t;}
static Thread *lookup(unsigned n) {assert(n == 1); return local;}
static unsigned type(uint32_t h) {return h;}
static uint32_t get(int id) {return -id-9;}
static void report(unsigned kind, unsigned function) {
    assert(kind == 2 && function == 10);
}

static unsigned delivered;
static int change(int enable) { (void)enable; return 1; }
static void invoke(uint32_t target,unsigned signal,unsigned arg) {
    assert(target==43 && signal==4 && !arg);
    ++delivered;
}
static int entry(uint32_t module,uint32_t prev,char *args,int show) {
    assert(module==5 && !prev && !strcmp(args,"-quiet") && show==10);
    return 27;
}
static void finish(int status) { assert(status==27); }
static void setup(void) {}
static int priority;
static void low(void) { priority=10*priority+1; }
static void high(void) { priority=10*priority+2; }

int main(void) {
    const char *chars="^xy]";
    char buf[12];
    assert(scan_members(&chars,(const unsigned char *)"abcxyz",6,buf)==3);
    assert(!strcmp(buf,"abc") && !*chars);
    uint32_t x;
    assert(scan_integer(" -0xff!",6,0,1,1,&x)==6 && x==0xffffff01);
    assert(scan_integer("0177",4,0,0,1,&x)==4 && x==127);
    assert(scan_real("-3.125",6,17,&x)==6 && x==0xfffce000);
    double z;
    assert(scan_real(" 5.6e2",5,33,&z)==6 && z==560);
    Initializer init[5]={{0,1,high},{0,0,low}};
    assert(launch_runtime(init,setup,"\"test game\" -quiet",5,entry,finish)==27);
    assert(priority==12);
    run_initializers(init,1);
    assert(priority==12);
    Initializer fini[2]={{0,1,high},{0,0,low}};
    run_finalizers(fini,0,1);
    assert(priority==1221);
    SignalRuntime sig={.change=change,.invoke=invoke};
    sig.action[4]=sig.action[7]=2;
    assert(set_signal(&sig,4,43)==2 && sig.active);
    assert(control_event(&sig,0)==1 && delivered==1);
    assert(!sig.active && !control_event(&sig,0));
    uint32_t blocks[64]={0};
    Arena arena={.data=blocks,.free_blocks=1,.rover=48};
    LateHeap heap={.dirty=1};
    blocks[8]=17;
    blocks[12]=48;
    blocks[13]=blocks[14]=4;
    blocks[24]=UINT32_MAX;
    uint32_t need;
    assert(resize_chunk(&heap,&arena,32,24,&need)==0);
    assert(blocks[8]==29 && blocks[15]==36 && blocks[2]==60 && blocks[3]==60);
    assert(resize_chunk(&heap,&arena,32,56,&need)==0);
    assert(blocks[8]==65 && !arena.free_blocks);
    assert(resize_chunk(&heap,&arena,32,72,&need)==2 && need==12);
    Gates g = {.bootstrap={3,1,0,0},.thread=current,.create=current,
               .wait=wait_handle,.release=release_handle,.close=close_handle};
    lock_file(&g,3);
    lock_file(&g,19);
    assert(called == 2 && g.files[3].depth == 2);
    unlock_file(&g,3);
    assert(released == 3);
    unlock_file(&g,19);
    assert(released == 15 && g.files[3].owner == 0);
    uint32_t flags[4] = {0};
    Files f = {.g=&g,.capacity=4,.mode=flags,.type=type};
    standard_handles(&f,get);
    assert(file_mode(&f,0)==0x4000);
    assert(file_mode(&f,1)==0x6000);
    discard_file(&f,1);
    assert(!f.handles[1] && add_handle(&f,9)==1);
    free(f.handles);

    Threads r = {.slot=1,.lock=lock,.unlock=unlock,.set=set,.lookup=lookup,
                 .init=default_thread_hook,.current=current,.close=close_handle};
    Thread t = {.handle=49};
    assert(attach_thread(&r,&t));
    assert(t.id==15 && local==&t);
    detach_thread(&r,1);
    assert(!local && !r.entries && closed==49);
    assert(require_thread(&r)->owned);
    shutdown_tls(&r,release_handle);
    assert(!local && r.slot==UINT32_MAX && released==1);
    MathRuntime m = {.report=report};
    install_handler(&m,default_handler);
    assert(log_failure(&m,10,-0.0)==-INFINITY && m.error==14);
    for (int i=128;i<256;i++) {
        double divisor = i/128.;
        assert(divide_double(31,divisor)==31.L/divisor);
        assert(reverse_float(31,divisor)==divisor/31.L);
    }
    return 0;
}
