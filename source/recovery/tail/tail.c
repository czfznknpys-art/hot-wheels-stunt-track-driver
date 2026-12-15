/* Watcom CRT tail, English executable. Numeric conversion uses the previously
   recovered arithmetic and character-writing primitives. */
#include "../../runtime/runtime.h"
#include <math.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

uint64_t round_unsigned(double value);
void fixed_digits(uint64_t n,char *dst,unsigned width);
double extract_exponent(double value,int *exponent);
double fraction_part(double x,double *whole);

void tail_set_hook(uint32_t *slot,uint32_t handler) {
    *slot=handler;
}

/* Return AL and restore the requested control word. The original compares
   positive and negative infinity to distinguish projective 287 arithmetic. */
int tail_probe_fpu(uint16_t control, int (*same_infinities)(void),
                   void (*reset)(void),void (*restore)(uint16_t)) {
    reset();
    int type=same_infinities() ? 2 : 3;
    reset();
    restore(control);
    return type;
}

static int decimal(char c) { return c>='0' && c<='9'; }
double tail_strtod(const char *s,const char **end,int *error) {
    const char *p=s;
    if (end) *end=s;
    while (*p==' ' || (*p>=9 && *p<=13)) ++p;
    int negative=(*p=='-');
    if (*p=='+' || negative) ++p;
    int point=0,seen=0,fraction=0,count=0;
    char digits[18];
    for (;;++p) {
        if (*p=='.' && !point) { point=1; continue; }
        if (!decimal(*p)) break;
        seen=1;
        fraction+=point;
        if (*p!='0' || count) {
            if (count<17) digits[count]=*p;
            ++count;
        }
    }
    if (!seen) return 0;
    int power=0;
    if (*p=='e' || *p=='E') {
        const char *mark=p++;
        int minus=*p=='-';
        if (*p=='+' || minus) ++p;
        if (!decimal(*p)) p=mark;
        else {
            while (decimal(*p)) {
                if (power<1000) power=10*power+(*p-'0');
                ++p;
            }
            if (minus) power=-power;
        }
    }
    if (end) *end=p;
    power-=fraction;
    if (count>17) { power+=count-17; count=17; }
    while (count && digits[count-1]=='0') { --count; ++power; }
    if (!count) return 0;
    digits[count]=0;
    int magnitude=power+count-1;
    if (magnitude>308 || magnitude< -308) {
        if (error) *error=14;
        if (magnitude<0) return 0;
        return negative ? -INFINITY : INFINITY;
    }
    double value=parse_digits(digits);
    if (power) value=scale_decimal(value,power);
    return negative ? -value : value;
}
void tail_scan_double(const char *s,double *out,int *error) {
    *out=tail_strtod(s,NULL,error);
}

/* CALL 4393d4 and POP EDI obtain the address immediately after the CALL.
   The inline table is stored high dword first on the original machine. */
const uint64_t *tail_table_address(const uint64_t *return_address) {
    return return_address;
}
const uint64_t *tail_thresholds(void) {
    static const uint64_t powers[]={
        0,1,10,100,1000,10000,100000,1000000,10000000,100000000,1000000000,
        UINT64_C(10000000000),UINT64_C(100000000000),UINT64_C(1000000000000),
        UINT64_C(10000000000000),UINT64_C(100000000000000),
        UINT64_C(1000000000000000),UINT64_C(10000000000000000),
        UINT64_C(100000000000000000),UINT64_C(1000000000000000000),
        UINT64_C(10000000000000000000),UINT64_MAX
    };
    return tail_table_address(powers);
}
int tail_scale_round(int point,double value,int precision,uint64_t *rounded) {
    if (point!=precision) value=scale_decimal(value,precision-point);
    *rounded=round_unsigned(value);
    const uint64_t *table=tail_thresholds();
    int length=precision;
    while (length<20 && *rounded>=table[length+1]) ++length;
    while (length>0 && *rounded<table[length]) --length;
    return length-precision;
}
void tail_digits(double value,int precision,int *point,int *sign,int mode,char out[20]) {
    *point=*sign=0;
    if (special_number(value,out)) return;
    uint64_t integer=0;
    if (value!=0) {
        if (value<0) { value=-value; *sign=-1; }
        int binary;
        extract_exponent(value,&binary);
        int estimate=(binary*3+(binary<0 ? -5 : 5))/10;
        *point=estimate;
        if (mode=='F') precision+=estimate;
        if (precision>=0) {
            if (precision>16) precision=16;
            double whole;
            int exact=fraction_part(value,&whole)==0 && estimate<precision;
            if (exact) precision=estimate;
            int correction=tail_scale_round(*point,value,precision,&integer);
            if (correction) {
                *point+=correction;
                if (mode=='F' || exact) precision+=correction;
                if (precision<1) precision=1;
                if (precision>16) precision=16;
                if (tail_scale_round(*point,value,precision,&integer)>0) {
                    ++*point;
                    ++precision;
                }
            }
        }
        if (!integer) {
            *sign=*point=0;
            if (mode=='F') precision-=estimate;
        }
    }
    if (precision<1) precision=1;
    if (precision>17) precision=17;
    fixed_digits(integer,out,(unsigned)precision);
}

/* Field size is the number of output characters, excluding any terminator.
   Restrict precision and widths to the 255-character printf workspace. */
void tail_field(char *out,double value,int precision,int plus,int width,
                int shift,int exp_width,char marker,char mode) {
    char digits[20],scratch[768];
    int length=0;
    if (width<=0 || width>255) return;
    if (special_number(value,digits)) {
        length=(int)strlen(digits);
        memcpy(scratch,digits,(size_t)length);
    } else {
        if (precision<0 || precision>255 || shift< -255 || shift>255) goto overflow;
        char format=mode;
        if (format=='G') {
            int exponent=value ? (int)runtime_floor(log10(fabs(value))) : 0;
            if (value && (exponent< -4 || exponent>=precision)) format='E';
            else {
                if (value) precision-=exponent+1;
                format='F';
                shift=0;
            }
        }
        if (format=='E' && (shift<=-precision || shift>=precision+2)) goto overflow;
        if (mode=='E') precision+=shift>0 ? 1 : shift;
        if (value && format!='E' && shift) value=scale_decimal(value,shift);
        int point,sign;
        tail_digits(value,precision,&point,&sign,format,digits);
        if (sign) scratch[length++]='-';
        else if (plus) scratch[length++]='+';
        if (format=='E') {
            if (precision-shift>width || precision<shift) goto overflow;
            length+=write_decimal(scratch+length,digits,shift,precision-shift);
            if (marker && length<width) scratch[length++]=marker;
            if (value) point-=shift;
            if (length>width) goto overflow;
            length+=write_exponent(scratch+length,point,exp_width,width-length);
        } else {
            if (length+point+1+precision>width) goto overflow;
            length+=write_decimal(scratch+length,digits,point,precision);
        }
    }
    if (length<=width) {
        memcpy(out,scratch,(size_t)length);
        right_align(out,length,width);
        return;
    }
overflow:
    memset(out,'*',(size_t)width);
}

typedef struct { int precision,remaining; unsigned char flags,conversion,pad; } FloatSpec;
char *tail_format(char out[256],const double **args,FloatSpec *spec) {
    spec->remaining=0;
    char code=spec->conversion;
    if (!code || !strchr("eEfFgG",code)) return out;
    int mode=code&0x5f;
    if (mode=='G') {
        if (!spec->precision) spec->precision=1;
        code-=2;
    }
    if (spec->precision==-1) spec->precision=6;
    tail_field(out,*(*args)++,spec->precision,0,255,mode!='F',3,code,(char)mode);
    if (*out=='*') spec->pad='*';
    out[255]=0;
    while (*out==' ') ++out;
    trim_decimal(out,spec->flags,spec->conversion);
    spec->precision=-1;
    return out;
}

/* Parent stack-resident state is valid only until the ready event. */
typedef struct TailThread TailThread;
typedef enum {
    TLS_START, TLS_INSTALL, EVENT_WAIT, HANDLE_CLOSE, TLS_ATTACH, TLS_ASSOCIATE,
    EVENT_READY, EXCEPT_INIT, START_HOOK, STOP_HOOK, EXCEPT_END, TLS_DETACH, THREAD_EXIT
} ThreadAction;
typedef struct {
    int initialized,external_tls;
    uint32_t tls_size,caller_id,caller_handle;
    uint32_t (*action)(ThreadAction,uint32_t,uint32_t);
    uint32_t (*event)(const char *name);
    uint32_t (*create)(TailThread *state,uint32_t *id);
} ThreadHost;
struct TailThread {
    void (*function)(void *);
    void *argument;
    uint32_t parent,stack_size,ready,handle;
};
static uint32_t page_up(uint32_t bytes) {
    return (bytes+4095u)&~4095u;
}
void tail_thread_exit(const ThreadHost *host) {
    host->action(STOP_HOOK,0,0);
    host->action(EXCEPT_END,0,0);
    if (!host->external_tls) host->action(TLS_DETACH,1,0);
    host->action(THREAD_EXIT,0,0);
}
int tail_thread_entry(const ThreadHost *host,const TailThread *state,uint32_t sp) {
    void (*function)(void *)=state->function;
    void *arg=state->argument;
    if (!host->external_tls) {
        sp-=(host->tls_size+3u)&~3u;
        if (!host->action(TLS_ATTACH,sp,host->tls_size)) {
            host->action(HANDLE_CLOSE,state->handle,0);
            return 0;
        }
    }
    uint32_t limit=state->stack_size ? page_up(sp-state->stack_size) : 0;
    host->action(TLS_ASSOCIATE,state->handle,limit);
    host->action(EVENT_READY,state->ready,0);
    host->action(EXCEPT_INIT,0,0);
    host->action(START_HOOK,0,0);
    function(arg);
    tail_thread_exit(host);
    return 1;
}
uint32_t tail_thread_create(ThreadHost *host,void (*function)(void *),void *arg,uint32_t bytes) {
    if (!host->initialized) {
        if (!host->action(TLS_START,0,0)) return UINT32_MAX;
        host->action(TLS_INSTALL,0,0);
        host->initialized=1;
    }
    char name[32];
    snprintf(name,sizeof name,"__bgnthd%x",host->caller_id);
    TailThread start={function,arg,host->caller_handle,page_up(bytes),host->event(name),0};
    uint32_t id;
    start.handle=host->create(&start,&id);
    if (!start.handle) id=UINT32_MAX;
    else host->action(EVENT_WAIT,start.ready,UINT32_MAX);
    host->action(HANDLE_CLOSE,start.ready,0);
    return id;
}

typedef struct TailStream TailStream;
struct TailStream {
    int descriptor;
    unsigned char mode;
    void *buffer;
    void (*lock)(int);
    void (*unlock)(int);
    void (*allocate)(TailStream *);
    int (*put)(int,TailStream *);
    int (*flush)(TailStream *);
};
int tail_write(const char *text,TailStream *stream) {
    stream->lock(stream->descriptor);
    if (!stream->buffer) stream->allocate(stream);
    int unbuffered=stream->mode&4;
    if (unbuffered) stream->mode=(stream->mode&~6)|2;
    int status=0;
    const char *p=text;
    while (*p) {
        if (stream->put((unsigned char)*p++,stream)==-1) {
            status=-1;
            break;
        }
    }
    if (unbuffered) {
        stream->mode=(stream->mode&~6)|4;
        if (!status) status=stream->flush(stream);
    }
    stream->unlock(stream->descriptor);
    return status ? status : (int)(p-text);
}
void tail_math_message(unsigned reason,const char *name,TailStream *error) {
    static const char *const labels[]={
        NULL,"Domain error","Argument singularity","Overflow range error",
        "Underflow range error","Total loss of significance","Partial loss of significance"
    };
    if (!reason || reason>6) return;
    tail_write(labels[reason],error);
    tail_write(" in ",error);
    tail_write(name,error);
    error->put('\n',error);
}
