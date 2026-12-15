#include <assert.h>
#include "services.c"
static unsigned calls,mode=7,locked,output;
static int next(Key *key)
{
    calls++;
    if(calls==1) return 0;
    if(calls==2) *key=(Key){65,0,3,0};
    else if(calls==3) *key=(Key){70,99,2,1};
    else return -1;
    return 1;
}
static void lock(unsigned i) { assert(!locked); locked=i+1; }
static void unlock(unsigned i) { assert(locked==i+1); locked=0; }
static unsigned get_mode(void) { return mode; }
static void set_mode(unsigned m) { mode=m; }
static void write_byte(unsigned ch) { assert(locked==2); output=ch; }
int main(void)
{
    Console c={.next_key=next,.lock=lock,.unlock=unlock,.mode=get_mode,
               .set_mode=set_mode,.write=write_byte,.pushed=123};
    int expected[]={123,65,65,65,0,99,0,99,-1};
    for(unsigned i=0;i<sizeof(expected)/sizeof(int);i++) {
        assert(read_console(&c)==expected[i]);
        assert(!locked && mode==7);
    }
    write_console(&c,0x123);
    assert(output==0x23 && !locked);
    uint32_t args[3],*p=args;
    assert(resume_report(&p)==1 && p==args+2);
}
