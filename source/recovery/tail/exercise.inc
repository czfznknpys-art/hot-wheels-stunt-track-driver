#include "tail.c"
#include <assert.h>

static int resets;
static void reset_fpu(void) { ++resets; }
static int same(void) { return 0; }
static void restore_fpu(uint16_t word) { assert(word==0x37f && resets==2); }

static char message[128];
static int pos,locks,flushes,fail_write;
static void lock(int fd) { assert(fd==2 && !locks); ++locks; }
static void unlock(int fd) { assert(fd==2 && locks==1); --locks; }
static void allocate(TailStream *s) { s->buffer=message; }
static int put(int c,TailStream *s) {
    assert(s->buffer==message);
    if (c!='\n') assert(locks==1 && s->mode==0x82);
    if (fail_write) return -1;
    message[pos++]=(char)c;
    return c;
}
static int flush(TailStream *s) {
    assert(s->mode==0x84);
    ++flushes;
    return 0;
}

static TailThread *pending;
static ThreadHost host;
static int executed,step;
static uint32_t event(const char *name) {
    assert(!strcmp(name,"__bgnthd3f5"));
    return 4;
}
static uint32_t create(TailThread *t,uint32_t *id) {
    pending=t;
    assert(t->parent==5 && t->stack_size==8192 && t->ready==4);
    *id=45;
    return 6;
}
static void execute(void *arg) {
    assert(step==8 && arg==&executed);
    ++executed;
}
static uint32_t action(ThreadAction op,uint32_t a,uint32_t b) {
    static const ThreadAction actions[]={
        TLS_START,TLS_INSTALL,EVENT_WAIT,TLS_ATTACH,TLS_ASSOCIATE,EVENT_READY,
        EXCEPT_INIT,START_HOOK,STOP_HOOK,EXCEPT_END,TLS_DETACH,THREAD_EXIT,HANDLE_CLOSE
    };
    assert(step<13 && op==actions[step]);
    ++step;
    if (op==EVENT_WAIT) {
        assert(a==4 && b==UINT32_MAX);
        assert(tail_thread_entry(&host,pending,0x808084));
    }
    if (op==TLS_ATTACH) assert(a==0x808000 && b==129);
    if (op==TLS_ASSOCIATE) assert(a==6 && b==0x806000);
    if (op==EVENT_READY || op==HANDLE_CLOSE) assert(a==4);
    return 1;
}
int main(void) {
    assert(tail_probe_fpu(0x37f,same,reset_fpu,restore_fpu)==3);
    TailStream s={2,0x84,NULL,lock,unlock,allocate,put,flush};
    tail_math_message(1,"sqrt",&s);
    assert(!strcmp(message,"Domain error in sqrt\n"));
    assert(flushes==3 && !locks);
    fail_write=1;
    assert(tail_write("fail",&s)==-1);
    assert(flushes==3 && !locks && s.mode==0x84);
    host=(ThreadHost){0,0,129,0x3f5,5,action,event,create};
    assert(tail_thread_create(&host,execute,&executed,4097)==45);
    assert(executed==1 && step==13);
    int error=0;
    assert(tail_strtod("1e-309",NULL,&error)==0 && error==14);
    error=0;
    assert(tail_strtod("-1e+309",NULL,&error)==-INFINITY && error==14);
    char field[32];
    tail_field(field,12345.5,3,0,3,0,3,'F','F');
    assert(!memcmp(field,"***",3));
    puts("Host callback, range and field limits PASS");
}
