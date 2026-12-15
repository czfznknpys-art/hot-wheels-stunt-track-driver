#include "arena.c"
#include "format.c"
#include "services.c"

static uint32_t reserve_page(uint32_t n)
{
    assert(n==4096);
    return 4096;
}
static int directory(const char *path) { return !strcmp(path,"data"); }
static int open_service(const char *path,unsigned flags,unsigned share,unsigned permission)
{
    assert(directory(path) && flags==6 && !share && permission==256);
    return 100;
}
static int get_key(void) { return 'Q'; }
static void echo_key(int ch) { assert(ch=='Q'); ++pos; }
static void failure(const char *message,int status) { assert(!strcmp(message,"error") && status==78); ++pos; }
static void launch(CrtProcess *p) { p->startup_callback(); }
static uint32_t module(void) { return 17; }
static void setup(int dll,uint32_t env,uint32_t handle) { assert(!dll && env==130 && handle==17); }
static void install(uint32_t handler) { assert(handler==500); }
static void construct(unsigned priority) { assert(priority==255); }

static void more_tests(const char *path)
{
    uint8_t *memory=calloc(1,8192);
    assert(memory);
    ArenaPool pool={memory,0,0,1,0,reserve_page,a};
    assert(crt_prepare_grow(&pool,10)==1);
    uint32_t block=crt_arena_take(memory,pool.first,4044);
    assert(block==4096+48);
    assert(!crt_arena_take(memory,pool.first,1));
    crt_arena_release(memory,pool.first,block);
    pool.mode=-2;
    assert(!crt_grow(&pool,10) && !crt_retry_allocation());
    char buf[512];
    int n;
    assert(crt_format(buf,"%s\\alpa%0.2d%0.2d.alp%n","car",1,15,&n)==16 && n==16);
    assert(!strcmp(buf,"car\\alpa0115.alp"));
    assert(crt_format(buf,"%s\\car%02d.tid","data",3)==14);
    assert(!strcmp(buf,"data\\car03.tid"));
    assert(crt_format(buf,"%-*.*s|%+04d|%#x|%.1hf|%P|%%|%.1f",4,2,"race",8,31u,98304,0x1234abu,1.25)>0);
    assert(!strcmp(buf,"ra  |+008|0x1f|1.5|001234AB|%|1.2"));
    assert(crt_format(buf,"%c%c%c %u:%d:%d",'a','b','c',123u,-12,0)==13);
    assert(!strcmp(buf,"abc 123:-12:0"));
    CrtStreams streams={.get=get_byte,.terminal=no};
    CrtFile file={.fd=1,.flags=CRT_READ};
    crt_setbuf(&streams,&file,memory);
    assert(file.size==4096 && file.buffer==memory && (file.flags&0x700)==0x100);
    const char text[]="prefix foo Z%ok";
    memcpy(memory,text,sizeof(text));
    file.count=sizeof(text)-1;
    char first=0;
    void *outputs[]={&first,buf,&n};
    assert(crt_scan(&streams,&file,"prefix %*3s %c%%%2s%n",outputs)==2);
    assert(first=='Z' && !strcmp(buf,"ok") && n==15);
    assert(crt_scan(&streams,&file,"%s",outputs)==-1);
    crt_setbuf(&streams,&file,NULL);
    assert(file.size==4096 && (file.flags&CRT_UNBUF) && file.buffer);
    free(file.buffer);
    for (int i=0;i<4096;i++) memory[i]=(uint8_t)(i*17);
    assert(crt_save_page(path,memory)==1);
    assert(!crt_load_page(path,memory+4096,4095));
    assert(crt_load_page(path,memory+4096,4096));
    assert(memcmp(memory,memory+4096,4096)==0);
    assert(crt_change_dir("data",directory,os_error)==0);
    assert(crt_change_dir("misc",directory,os_error)==-1);
    assert(crt_open_default("data",6,256,open_service)==100);
    assert(crt_process_id()==(uint32_t)getpid());
    pos=0;
    assert(crt_get_echo(0,get_key,echo_key)=='Q' && pos==1);
    assert(crt_get_echo(1,get_key,echo_key)=='Q' && pos==1);
    crt_report("error",78,directory,failure);
    crt_report("data",78,directory,failure);
    assert(pos==2);
    CrtProcess process={NULL,memory};
    CrtHooks hooks={module,setup,install,b,construct};
    crt_entry(&process,a,launch);
    crt_init_process(&process,&hooks,500,130,0x70000);
    uint32_t limit;
    memcpy(&limit,crt_thread(&process),4);
    assert(limit==0x70000 && crt_thread_field(&process)==memory+218);
    CrtFpu fpu;
    uint32_t saved=0x4aEEdead;
    assert(crt_single_precision(&fpu,&saved)==0x4aee007f);
    assert(fpu.control==127 && !fpu.status && fpu.tags==0xffff);
    free(memory);
    puts("PASS arena growth, format, scanner, startup and service fixtures");
}
