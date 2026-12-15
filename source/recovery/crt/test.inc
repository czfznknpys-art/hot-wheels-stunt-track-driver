#include <assert.h>
#include <stdio.h>
#include "descriptors.c"
#include "primitives.c"
#include "streams.h"

static int yes(int fd) { return fd == 1; }
static int no(int fd) { return fd == 0; }
static int os_error(void) { return -1; }
static int bytes_written, pos, last_origin;
static int send_bytes(int fd,const void *p,uint32_t n)
{
    (void)p;
    if (!fd) return 0;
    int done = n > 3 ? 3 : (int)n;
    bytes_written += done;
    return done;
}
static int recv_bytes(int fd,void *p,uint32_t n)
{
    memset(p,fd,n);
    return (int)n;
}
static int seek_file(int fd,int32_t offset,int origin)
{
    (void)fd;
    last_origin = origin;
    return pos += offset;
}
static int get_byte(CrtFile *f)
{
    if (!f->count) {
        f->flags |= CRT_EOF;
        return -1;
    }
    --f->count;
    return *f->cursor++;
}
static void clear_fd(int fd) { pos = -fd; }
static int open_count;
static int open_file(const char *name,unsigned access,unsigned share,unsigned disp,unsigned attr)
{
    assert(strcmp(name,"save.dat")==0 && access==4 && share==2 && attr==1);
    if (!open_count++) {
        assert(disp==5);
        return -1;
    }
    assert(disp==2);
    return 12;
}
static void *allocate(uint32_t n) { return n < 40 ? malloc(n) : NULL; }
static uint32_t size_of(void *p) { assert(p); return 8; }
static uint32_t last_size;
static void *resize_block(void *p,uint32_t n) { assert(p); last_size=n; return NULL; }
static char trace[32];
static int step;
static void a(void) {trace[step++]='A';}
static void b(void) {trace[step++]='B';}
static void c(void) {trace[step++]='C';}
static void finish(int l,int h) {assert(!l && h==255);trace[step++]='F';}
static void quit(int status) {assert(status==42);trace[step++]='Q';}

#include "more.inc"
int main(int argc,char **argv)
{
    CrtStreams s = {.terminal=yes,.get=get_byte,.write=send_bytes,.seek=seek_file};
    CrtFile *f[23];
    for (int i=0;i<23;i++) {
        f[i]=crt_acquire(&s);
        assert(f[i] && !!(f[i]->flags&CRT_DYNAMIC)==(i>=20));
    }
    crt_recycle(&s,f[22]);
    assert(crt_acquire(&s)==f[22] && (f[22]->flags&CRT_DYNAMIC));
    CrtFile *fp=f[7];
    fp->fd=1;
    fp->flags|=CRT_EOF;
    assert(crt_pushback(&s,fp,'X')=='X');
    assert(fp->size==134 && !(fp->flags&CRT_EOF));
    assert(crt_pushback(&s,fp,'Y')=='Y');
    char buf[32];
    assert(crt_read_line(&s,fp,buf,sizeof(buf))==buf && !strcmp(buf,"YX"));
    assert(crt_read_line(&s,fp,buf,sizeof(buf))==NULL);
    const char text[] = "   test abc\n";
    memcpy(fp->buffer,text,sizeof(text));
    fp->cursor=fp->buffer;
    fp->count=sizeof(text)-1;
    CrtScan scan={crt_file_get,crt_file_unget,fp,-1,1,&s};
    assert(crt_token(&scan,buf)==7 && !strcmp(buf,"test"));
    assert(crt_spaces(&scan)==1);
    uint16_t wide[4]={0};
    scan.mode=33;
    scan.width=3;
    assert(crt_chars(&scan,wide)==3 && wide[0]=='a' && wide[2]=='c');
    assert(crt_read_line(&s,fp,buf,2) && !strcmp(buf,"\n"));
    assert(crt_chars(&scan,wide)==0 && (scan.mode&2));
    fp->flags|=CRT_DIRTY;
    fp->count=11;
    assert(crt_pushback(&s,fp,'Y')==-1);
    assert(crt_flush_all(&s)==23 && bytes_written==11 && !fp->count);
    fp->flags|=CRT_DIRTY;
    fp->fd=0;
    fp->count=9;
    assert(crt_fflush(&s,fp)==-1 && (fp->flags&CRT_ERR) && s.error==12);
    fp->flags&=~CRT_TERM;
    fp->count=5;
    pos=20;
    assert(crt_flush(&s,fp)==0 && pos==15 && last_origin==1);
    assert(crt_fflush(&s,NULL)==0);
    free(fp->buffer);
    for (int i=0;i<23;i++) crt_recycle(&s,f[i]);
    crt_dispose(&s);
    assert(!s.active && !s.idle);
    CrtIO io={.read=recv_bytes,.write=send_bytes,.seek=seek_file,.close=yes,.append=no,
              .clear=clear_fd,.last_error=os_error};
    assert(crt_fd_read(&io,1,buf,4)==4 && buf[3]==1);
    assert(crt_fd_write(&io,0,buf,5)==0 && io.error==12 && last_origin==2);
    assert(crt_fd_seek(&io,1,-5,1)==10 && crt_fd_tell(&io,1)==10);
    assert(crt_fd_close(&io,0)==-1 && io.error==4);
    assert(crt_fd_close(&io,1)==0 && pos==-1);
    CrtOpen api={0,open_file,os_error};
    assert(crt_create(&api,"save.dat",96,256,4,2)==12 && open_count==2);
    CrtHeap heap={allocate,free,size_of,resize_block};
    char *p=crt_resize(&heap,NULL,8);
    strcpy(p,"abc");
    assert(!crt_resize(&heap,p,100) && last_size==8);
    p=crt_resize(&heap,p,20);
    assert(!strcmp(p,"abc"));
    assert(!crt_resize(&heap,p,0));
    assert(!strcmp(crt_arguments("\"my game.exe\"  -xyz"),"-xyz"));
    assert(!strcmp(crt_arguments("game.exe\tfile"),"file"));
    p=buf;
    uint32_t count=0;
    crt_store_char(&p,&count,'x');
    assert(p==buf+1 && count==1 && *buf=='x');
    CrtShutdown hooks={a,b,c,a,c,finish,a,quit};
    crt_normal_exit(&hooks,42);
    assert(!strcmp(trace,"ABBCACFAQ"));
    assert(crt_truncate(-1.75L)==-1 && crt_truncate(1.5L)==1);
    assert(argc==2); more_tests(argv[1]);
    puts("PASS stream, shutdown, descriptor, allocation and formatting fixtures");
}
