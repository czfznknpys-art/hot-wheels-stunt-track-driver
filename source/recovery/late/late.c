/* STUNT's late Watcom library. External operations use caller-supplied services. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* 004366ae hex_digit */
int hex_digit(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') c += 32;
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
}

/* 004366d5 scan_limited */
int scan_limited(uint32_t *left, const uint8_t *flags, int (*read_char)(void)) {
    if (!(*left)--) return -1;
    int ch = read_char();
    return *flags & 2 ? -1 : ch;
}

/* 004366fb allocation_payload */
uint32_t allocation_payload(uint32_t header) {
    return (header & ~1u) - 4;
}

/* 00436db2 compare_folded */
int compare_folded(const unsigned char *a, const unsigned char *b) {
    for (;;) {
        int x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y || !x) return x - y;
    }
}

/* 00437f8a upper_ascii */
int upper_ascii(int c) {
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* 00437e89 format_unsigned */
/* 00437f25 format_unsigned */
char *format_unsigned(uint32_t n, char *dst, unsigned radix) {
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    char tmp[32];
    unsigned count = 0;
    if (radix < 2 || radix > 36) return NULL;
    do {
        tmp[count++] = digits[n % radix];
        n /= radix;
    } while (n);
    unsigned i = 0;
    while (count) dst[i++] = tmp[--count];
    dst[i] = 0;
    return dst;
}

/* 00437ed3 format_signed */
/* 00437f6f format_signed */
char *format_signed(int32_t value, char *dst, unsigned radix) {
    if (radix == 10 && value < 0) {
        dst[0] = '-';
        format_unsigned(0u - (uint32_t)value, dst + 1, radix);
        return dst;
    }
    return format_unsigned(value, dst, radix);
}

/* 004391f6 fraction_part */
double fraction_part(double x, double *whole) {
    *whole = trunc(x);
    return x - *whole;
}

/* 00439210 digit_correction */
int digit_correction(int guess, uint64_t n) {
    int digits = 0;
    while (n) {
        ++digits;
        n /= 10;
    }
    return digits - guess;
}

/* 0043924a round_unsigned */
uint64_t round_unsigned(double x) {
    uint64_t bits;
    memcpy(&bits, &x, 8);
    int shift = (int)(bits >> 52) - 1075;
    uint64_t significand = (bits & ((UINT64_C(1)<<52)-1)) | (UINT64_C(1)<<52);
    if (shift >= 64 || shift < -53) return 0;
    if (shift >= 0) return significand << shift;
    uint64_t units = significand >> -shift;
    uint64_t tail = significand - (units << -shift);
    uint64_t half = UINT64_C(1) << (-shift-1);
    return units + (tail > half || (half == tail && (units & 1)));
}

/* 004392b5 fixed_digits */
void fixed_digits(uint64_t n, char *dst, unsigned width) {
    dst[width] = 0;
    while (width) {
        dst[--width] = '0' + n % 10;
        n /= 10;
    }
}

/* 00439af4 extract_exponent */
double extract_exponent(double value, int *exponent) {
    uint64_t bits;
    memcpy(&bits, &value, 8);
    *exponent = 0;
    if (bits << 1) {
        *exponent = (int)((bits >> 52) & 2047) - 1022;
        bits = (bits & UINT64_C(0x800fffffffffffff)) | UINT64_C(0x3fe0000000000000);
        memcpy(&value, &bits, 8);
    }
    return value;
}

/* 004393d8 adjusted_divide */
/* 0043998b adjusted_divide */
long double adjusted_divide(long double x, long double y) {
    /* Test the fraction prefix for a defective Pentium FDIV lookup row. */
    if (isfinite(y) && y != 0) {
        int exponent;
        unsigned prefix = (unsigned)(frexpl(fabsl(y), &exponent) * 256) & 127;
        unsigned row = prefix >> 3;
        if ((prefix & 7) == 7 && row >= 1 && row <= 13 && (row-1)%3 == 0) {
            long double factor = ilogbl(fabsl(x)) == -16382 ? 1.0625L : 0.9375L;
            x *= factor;
            y *= factor;
        }
    }
    return x/y;
}

/* 0043999e reverse_divide */
/* 004399b1 reverse_divide */
long double reverse_divide(long double x, long double y) {
    return adjusted_divide(y,x);
}

/* 004399c4 divide_float */
long double divide_float(long double x, float y) {
    return isfinite(y) ? adjusted_divide(x,y) : x/y;
}

/* 00439a10 divide_double */
long double divide_double(long double x, double y) {
    return isfinite(y) ? adjusted_divide(x,y) : x/y;
}

/* 00439a5c reverse_float */
long double reverse_float(long double x, float y) {
    return isfinite(y) ? adjusted_divide(y,x) : y/x;
}

/* 00439aa8 reverse_double */
long double reverse_double(long double x, double y) {
    return isfinite(y) ? adjusted_divide(y,x) : y/x;
}

/* 00439c48 detect_divide_bug */
void detect_divide_bug(unsigned cpu, uint8_t *flags) {
    if (cpu >= 3) {
        volatile long double quotient = 4195835.L / 3145727.L;
        if (4195835.L - quotient * 3145727.L > 1e-8) *flags |= 1;
    }
}

typedef struct {
    uint32_t kind, function;
    double a, b, result;
} MathFailure;

typedef int (*ErrorHook)(MathFailure *);
typedef struct {
    ErrorHook handle;
    void (*report)(unsigned kind, unsigned function);
    int error;
} MathRuntime;

/* 00439d1a default_handler */
/* 00439dcb default_handler */
int default_handler(MathFailure *error) {
    (void)error;
    return 0;
}

/* 00439c9d install_handler */
void install_handler(MathRuntime *rt, ErrorHook hook) {
    rt->handle = hook;
}

/* 00439ceb dispatch_failure */
double dispatch_failure(MathRuntime *rt, MathFailure *f) {
    if (!rt->handle(f)) {
        rt->report(f->kind, f->function);
        rt->error = f->kind == 1 ? 13 : 14;
    }
    return f->result;
}

/* 00439b6d math_failure */
double math_failure(MathRuntime *rt, unsigned flags, double a, double b) {
    unsigned kind = flags & 64 ? 1 : flags & 128 ? 2 : flags & 256 ? 3 :
                    flags & 2048 ? 4 : flags & 512 ? 6 : flags & 1024 ? 5 : 0;
    double result = flags & 4096 ? -INFINITY : flags & 8192 ? 0 :
                    flags & 16384 ? 1 : flags & 32768 ? INFINITY : b;
    MathFailure f = {kind, flags & 31, a, b, result};
    return dispatch_failure(rt, &f);
}

/* 00439b63 unary_failure */
double unary_failure(MathRuntime *rt, unsigned flags, double value) {
    return math_failure(rt, flags, value, value);
}

/* 004391ba log_failure */
double log_failure(MathRuntime *rt, unsigned function, double x) {
    function &= 31;
    return unary_failure(rt, function | (function != 8 && x == 0 ? 0x1080 : 0x1040), x);
}

/* 00439d1f standard_stream */
uint8_t *standard_stream(uint8_t *table, unsigned index) {
    return index < 4 ? table + index * 26 : NULL;
}

typedef struct {
    int crt;
    uint32_t os;
    uint32_t (*last)(void);
    int (*remove_file)(const char *);
} FileErrors;

/* 00436991 record_os_error */
int record_os_error(FileErrors *e, uint32_t code) {
    static const int table[] = {0,9,1,1,11,6,4,5,5,5,2,3,-1,-1,7,8,6,8,1,-1};
    e->os = code;
    e->crt = code == 123 ? 1 : code == 206 ? 9 : code == 183 ? 7 :
             table[code < 19 ? code : 19];
    return -1;
}

/* 004369e2 record_last_error */
int record_last_error(FileErrors *e) {
    return record_os_error(e, e->last());
}

/* 00437b82 remove_path */
int remove_path(FileErrors *e, const char *path) {
    return e->remove_file(path) ? 0 : record_last_error(e);
}

/* 00436d18 increment_serial */
uint32_t increment_serial(uint32_t *counter) {
    return ++*counter;
}

/* 00436d2a create_access */
void create_access(unsigned flags, uint32_t *access, uint32_t *attributes) {
    *access = flags & 1 ? 0x80000000u : 0xc0000000u;
    *attributes = (flags & 1 ? 1 : 128) | (flags & 6);
}

/* 00436d57 open_access */
void open_access(unsigned mode, uint32_t *access, uint32_t *attributes) {
    *access = mode == 2 ? 0xc0000000u : mode == 1 ? 0x40000000u : 0x80000000u;
    *attributes = mode == 1 || mode == 2 ? 128 : 1;
}

/* 00436d83 share_access */
unsigned share_access(unsigned mode) {
    return !mode || mode == 64 ? 3 : mode == 32 ? 1 : mode == 48 ? 2 : 0;
}

typedef struct {
    uint32_t handle, initialized, owner, depth;
} Gate;
typedef struct {
    Gate table, other, files[16], heap, bootstrap, output, signal;
    uint32_t (*thread)(void), (*create)(void);
    void (*wait)(uint32_t), (*release)(uint32_t), (*close)(uint32_t);
} Gates;

/* 00437595 destroy_gate */
void destroy_gate(Gates *g, Gate *gate) {
    if (gate->initialized) g->close(gate->handle);
    gate->initialized = gate->owner = gate->depth = 0;
}

/* 004376aa leave_gate */
void leave_gate(Gates *g, Gate *gate) {
    if (gate->depth && --gate->depth == 0) {
        gate->owner = 0;
        g->release(gate->handle);
    }
}

/* 00437648 enter_gate */
void enter_gate(Gates *g, Gate *gate) {
    uint32_t thread = g->thread();
    if (thread != gate->owner) {
        if (!gate->initialized) {
            enter_gate(g, &g->bootstrap);
            if (!gate->initialized) {
                gate->handle = g->create();
                gate->initialized = 1;
            }
            leave_gate(g, &g->bootstrap);
        }
        g->wait(gate->handle);
        gate->owner = thread;
    }
    ++gate->depth;
}

/* 004375c1 lock_table */
void lock_table(Gates *g) { enter_gate(g,&g->table); }
/* 004375cb unlock_table */
void unlock_table(Gates *g) { leave_gate(g,&g->table); }
/* 004375d5 lock_file */
void lock_file(Gates *g, unsigned fd) { enter_gate(g,&g->files[fd & 15]); }
/* 004375e2 unlock_file */
void unlock_file(Gates *g, unsigned fd) { leave_gate(g,&g->files[fd & 15]); }
/* 00437613 lock_heap */
void lock_heap(Gates *g) { enter_gate(g,&g->heap); }
/* 0043761a unlock_heap */
void unlock_heap(Gates *g) { leave_gate(g,&g->heap); }
/* 00437624 lock_other */
void lock_other(Gates *g) { enter_gate(g,&g->other); }
/* 0043762b unlock_other */
void unlock_other(Gates *g) { leave_gate(g,&g->other); }
/* 00437635 lock_output */
void lock_output(Gates *g) { enter_gate(g,&g->output); }
/* 0043763c unlock_output */
void unlock_output(Gates *g) { leave_gate(g,&g->output); }
/* 00437643 lock_signal */
void lock_signal(Gates *g) { enter_gate(g,&g->signal); }
/* 004376a5 unlock_signal */
void unlock_signal(Gates *g) { leave_gate(g,&g->signal); }

typedef struct {
    Gates *g;
    uint32_t *handles, *mode;
    unsigned count, capacity;
    unsigned (*type)(uint32_t);
} Files;

/* 00436ba0 add_handle */
/* 004375f2 add_handle */
int add_handle(Files *f, uint32_t handle) {
    lock_table(f->g);
    unsigned n = 0;
    while (n < f->count && f->handles[n]) ++n;
    if (n == f->count) {
        uint32_t *larger = realloc(f->handles, (n+1)*sizeof(uint32_t));
        if (!larger) {
            unlock_table(f->g);
            return -1;
        }
        f->handles = larger;
        ++f->count;
    }
    f->handles[n] = handle;
    unlock_table(f->g);
    return (int)n;
}

/* 00436cb5 forget_handle */
void forget_handle(Files *f, int fd) {
    lock_table(f->g);
    if (fd > 0 && (unsigned)fd < f->count) f->handles[fd] = 0;
    unlock_table(f->g);
}

/* 004375f7 discard_file */
void discard_file(Files *f, unsigned fd) {
    destroy_gate(f->g, &f->g->files[fd & 15]);
    forget_handle(f,fd);
}

/* 00436ce1 standard_handles */
void standard_handles(Files *f, uint32_t (*get)(int)) {
    f->count = 0;
    f->handles = NULL;
    for (int i = -10; i >= -12; --i) add_handle(f, get(i));
}

/* 00436df9 character_device */
int character_device(Files *f, unsigned fd) {
    uint32_t h = f->handles[fd];
    lock_file(f->g,fd);
    int result = f->type(h) == 2;
    unlock_file(f->g,fd);
    return result;
}

/* 00436e3a file_mode */
uint32_t file_mode(Files *f, unsigned fd) {
    if (fd >= f->capacity) return 0;
    if (fd <= 3 && !(f->mode[fd] & 0x4000)) {
        f->mode[fd] |= 0x4000;
        if (character_device(f,fd)) f->mode[fd] |= 0x2000;
    }
    return f->mode[fd];
}

/* 00436e8f set_file_mode */
void set_file_mode(Files *f, unsigned fd, uint32_t mode) {
    f->mode[fd] = mode | 0x4000;
}

/* 00436efd needs_console_handler */
int needs_console_handler(unsigned interrupt, unsigned quit) {
    return (interrupt != 2 && interrupt != 3) || (quit != 2 && quit != 3);
}

/* 00436f3c register_console_handler */
int register_console_handler(int *active, int (*change)(int)) {
    if (!*active && change(1)) *active = 1;
    return *active;
}

/* 00436f68 remove_console_handler */
int remove_console_handler(int *active, int (*change)(int)) {
    if (*active && change(0)) *active = 0;
    return !*active;
}

/* 00437109 reset_signals */
void reset_signals(uint64_t *slots, const uint64_t *defaults) {
    memcpy(slots+1, defaults+1, 12*sizeof(uint64_t));
}

/* 0043772e allocate_tls */
int allocate_tls(uint32_t *slot, unsigned version, uint32_t (*allocate)(void)) {
    do {
        *slot = allocate();
    } while ((version & 0x8000) && *slot <= 2);
    return *slot != UINT32_MAX;
}

/* 0043781e free_tls */
void free_tls(uint32_t *slot, void (*release)(uint32_t)) {
    if (*slot != UINT32_MAX) release(*slot);
    *slot = UINT32_MAX;
}

/* 004376cf get_thread */
void *get_thread(unsigned slot, void *(*lookup)(unsigned), void *(*fallback)(void)) {
    void *thread = lookup(slot);
    return thread ? thread : fallback();
}

typedef struct {
    int (*debugger)(const char *);
    void (*write_error)(const char *, size_t);
    void (*terminate)(unsigned);
} Fatal;

/* 00437f98 debug_report */
int debug_report(Fatal *f, const char *s) {
    return f->debugger ? f->debugger(s) : 0;
}

/* 00437fbe fatal_exit */
void fatal_exit(Fatal *f, const char *s, unsigned code) {
    f->write_error(s,strlen(s));
    f->terminate(code);
}

/* 00437ff5 report_fatal */
void report_fatal(Fatal *f, const char *s, unsigned code) {
    if (!debug_report(f,s)) fatal_exit(f,s,code);
}

/* 00437eee missing_float */
void missing_float(Fatal *f) {
    report_fatal(f,"Floating-point support not loaded\r\n",1);
}

/* 00438232 abnormal_exit */
void abnormal_exit(Fatal *f) {
    report_fatal(f,"ABNORMAL TERMINATION\r\n",255);
}

/* 0043822c abort_with_hook */
void abort_with_hook(Fatal *f, void (*hook)(void)) {
    hook();
    abnormal_exit(f);
}

typedef struct {
    uint32_t seed, id, handle;
    uint8_t owned;
} Thread;
typedef struct Entry {
    struct Entry *next;
    uint32_t id;
    Thread *thread;
    unsigned owned;
} Entry;
typedef int (*ThreadHook)(Thread *);
typedef struct {
    uint32_t slot;
    Entry *entries;
    ThreadHook start, stop, init;
    void (*lock)(void), (*unlock)(void);
    void (*set)(unsigned,Thread *);
    Thread *(*lookup)(unsigned);
    void (*close)(uint32_t);
    uint32_t (*current)(void);
    Fatal *fatal;
} Threads;

/* 00438a14 default_thread_hook */
int default_thread_hook(Thread *t) {
    (void)t;
    return 0;
}

/* 00438a17 thread_start */
int thread_start(Threads *r, Thread *t) { return r->start(t); }
/* 00438a1e thread_stop */
int thread_stop(Threads *r, Thread *t) { return r->stop(t); }
/* 00438a25 thread_init */
int thread_init(Threads *r, Thread *t) { return r->init(t); }

static void swap_hook(ThreadHook *src, ThreadHook *dst) {
    if (src) {
        ThreadHook old = *dst;
        *dst = *src;
        *src = old;
    }
}

/* 00438a2c swap_thread_hooks */
void swap_thread_hooks(Threads *r, ThreadHook *start, ThreadHook *stop, ThreadHook *init) {
    swap_hook(start,&r->start);
    swap_hook(stop,&r->stop);
    swap_hook(init,&r->init);
}

/* 004376ef initialize_thread */
Thread *initialize_thread(Threads *r, Thread *t) {
    if (!t) {
        t = calloc(1,sizeof(*t));
        if (!t) return NULL;
        t->owned = 1;
    }
    t->seed = 1;
    t->id = r->current();
    return t;
}

/* 00438379 register_thread */
int register_thread(Threads *r, uint32_t id, Thread *t) {
    r->lock();
    Entry *e = calloc(1,sizeof(*e));
    if (e && thread_init(r,t)) {
        free(e);
        e = NULL;
    }
    if (e) {
        *e = (Entry){r->entries,id,t,t->owned};
        r->entries = e;
    }
    r->unlock();
    return e != NULL;
}

/* 004383da unregister_thread */
void unregister_thread(Threads *r, uint32_t id) {
    r->lock();
    for (Entry **p = &r->entries; *p; p=&(*p)->next) {
        Entry *e = *p;
        if (e->id == id) {
            if (e->owned) free(e->thread);
            *p = e->next;
            free(e);
            break;
        }
    }
    r->unlock();
}

/* 00438424 free_thread_list */
/* 00438465 free_thread_list */
void free_thread_list(Entry *head) {
    while (head) {
        Entry *next = head->next;
        if (head->owned) free(head->thread);
        free(head);
        head = next;
    }
}

/* 0043777a attach_thread */
int attach_thread(Threads *r, Thread *t) {
    if (r->slot == UINT32_MAX) return 0;
    t = initialize_thread(r,t);
    if (!t) return 0;
    if (!register_thread(r,t->id,t)) {
        if (t->owned) free(t);
        return 0;
    }
    r->set(r->slot,t);
    return 1;
}

/* 004377c7 detach_thread */
void detach_thread(Threads *r, int close_handle) {
    if (r->slot == UINT32_MAX) return;
    Thread *t = r->lookup(r->slot);
    if (!t) return;
    uint32_t h = t->handle;
    unregister_thread(r,t->id);
    r->set(r->slot,NULL);
    if (h && close_handle) r->close(h);
}

/* 00437814 shutdown_tls */
void shutdown_tls(Threads *r, void (*release)(uint32_t)) {
    detach_thread(r,1);
    free_tls(&r->slot,release);
}

/* 00438342 require_thread */
Thread *require_thread(Threads *r) {
    Thread *t = attach_thread(r,NULL) ? r->lookup(r->slot) : NULL;
    if (!t) report_fatal(r->fatal,"Thread has no thread-specific data\r\n",1);
    return t;
}

/* The scanner takes bounded input spans in place of a Watcom FILE callback. */
static int scan_space(unsigned c) { return c == ' ' || (c>=9 && c<=13); }

/* 0043600c assign_scanned */
void assign_scanned(unsigned flags, void *dest, uint32_t value) {
    if (!(flags & 1)) return;
    if (flags & 16) {
        uint16_t word = (uint16_t)value;
        memcpy(dest,&word,2);
    } else memcpy(dest,&value,4);
}

/* 0043606a scan_class */
const char *scan_class(const char *spec, uint8_t bits[32]) {
    memset(bits,0,32);
    if (!*spec) return spec+1;
    do {
        unsigned c = (unsigned char)*spec++;
        bits[c/8] |= 1u << (c%8);
    } while (*spec && *spec != ']');
    return *spec ? spec+1 : spec;
}

/* 004360ad scan_members */
unsigned scan_members(const char **spec, const unsigned char *input,
                      unsigned width, char *out) {
    uint8_t bits[32];
    int inverse = **spec == '^';
    *spec = scan_class(*spec + inverse,bits);
    unsigned n=0;
    while (n < width) {
        unsigned c=input[n];
        if (!!(bits[c/8] & (1u<<(c%8))) == inverse) break;
        if (out) out[n] = c;
        ++n;
    }
    if (n && out) out[n]=0;
    return n;
}

/* 004364be scan_integer */
unsigned scan_integer(const char *s, unsigned width, unsigned base,
                      int sign, unsigned flags, void *dest) {
    const char *p=s;
    while (scan_space(*p)) ++p;
    const char *end=p+width;
    int negative = p<end && sign && *p=='-';
    if (negative || (p<end && sign && *p=='+')) ++p;
    if ((!base || base==16) && p<end && *p=='0') {
        if (end-p>1 && (p[1]=='x' || p[1]=='X')) {
            base=16;
            p+=2;
        } else if (!base) base=8;
    }
    if (!base) base=10;
    const char *digits=p;
    uint32_t value=0;
    int colon=0;
    while (p<end) {
        unsigned d=hex_digit(*p);
        if (d < base) value=value*base+d;
        else if (!colon && *p==':' && (flags&128)) colon=1;
        else break;
        ++p;
    }
    if (p==digits) return 0;
    assign_scanned(flags,dest,negative ? 0u-value : value);
    return (unsigned)(p-s);
}

/* 004361a7 scan_real */
unsigned scan_real(const char *s, unsigned width, unsigned flags, void *dest) {
    const char *p=s;
    while (scan_space(*p)) ++p;
    const char *start=p, *end=p+width;
    if (p<end && (*p=='+' || *p=='-')) ++p;
    const char *first=p;
    uint32_t units=0, fraction=0;
    while (p<end && hex_digit(*p)<10) units=units*10+(*p++-'0');
    if (p<end && *p=='.') {
        const char *point=p++;
        while (p<end && hex_digit(*p)<10) ++p;
        if (point==first && point+1==p) return 0;
        for (const char *q=p; q>point+1;) fraction=(fraction+(*--q-'0')*65536u)/10;
    } else if (p==first) return 0;
    if (!(flags&16) && p<end && (*p=='E' || *p=='e')) {
        ++p;
        if (p<end && (*p=='+' || *p=='-')) ++p;
        if (p<end && hex_digit(*p)>=10) return 0;
        while (p<end && hex_digit(*p)<10) ++p;
    }
    if (flags&1) {
        if (flags&16) {
            uint32_t fixed=(units<<16)+fraction;
            if (*start=='-') fixed=0u-fixed;
            memcpy(dest,&fixed,4);
        } else {
            char buf[80];
            if ((size_t)(p-start)>=sizeof buf) return 0;
            memcpy(buf,start,p-start);
            buf[p-start]=0;
            double number=strtod(buf,NULL);
            if (flags&96) memcpy(dest,&number,8);
            else {
                float single=(float)number;
                memcpy(dest,&single,4);
            }
        }
    }
    return (unsigned)(p-s);
}

/* 00436986 check_os_status */
int check_os_status(FileErrors *e, uint32_t status) {
    return status ? record_os_error(e,status) : 0;
}

/* 00436b5b descriptors_full */
int descriptors_full(const Files *f) {
    if (f->count < f->capacity) return 0;
    for (unsigned i=0;i<f->count;++i) if (!f->handles[i]) return 0;
    return 1;
}

/* 00436c19 replace_handle */
void replace_handle(Files *f, unsigned fd, uint32_t h, void (*set)(int,uint32_t)) {
    lock_table(f->g);
    if (fd<3) set(-10-(int)fd,h);
    if (fd>=f->count) {
        uint32_t *larger=realloc(f->handles,((size_t)fd+1)*sizeof(*larger));
        if (!larger) {
            unlock_table(f->g);
            return;
        }
        f->handles=larger;
        while (f->count<fd) f->handles[f->count++]=0;
        ++f->count;
    }
    f->handles[fd]=h;
    unlock_table(f->g);
}

typedef struct {
    char *base,*current;
    uint32_t flags,fd,size;
} FileStream;

/* 00436ae2 configure_buffer */
int configure_buffer(Gates *g, FileStream *f, char *buf, unsigned mode,
                     uint32_t size, void (*dispose)(FileStream *), void (*init)(FileStream *)) {
    if (size>INT32_MAX || (mode!=256 && mode!=512 && mode!=1024) || (buf && !size)) return -1;
    lock_file(g,f->fd);
    dispose(f);
    if (size) f->size=size;
    f->base=f->current=buf;
    f->flags=(f->flags&~0x700u)|mode;
    if (!buf) init(f);
    unlock_file(g,f->fd);
    return 0;
}

typedef struct StreamNode {
    struct StreamNode *next;
    FileStream *stream;
    unsigned index;
} StreamNode;

/* 00437aa2 list_streams */
StreamNode *list_streams(FileStream *table, Fatal *fatal) {
    table[2].flags=(table[2].flags&~0x700u)|0x400;
    StreamNode *head=NULL;
    for (unsigned i=0;table[i].flags;++i) {
        StreamNode *node=malloc(sizeof(*node));
        if (!node) node=malloc(sizeof(*node));
        if (!node) {
            report_fatal(fatal,"Not enough memory to allocate file structures\r\n",1);
            break;
        }
        *node=(StreamNode){head,table+i,i};
        head=node;
    }
    return head;
}

/* 00437b2a close_streams */
unsigned close_streams(StreamNode *node,unsigned first,void (*close)(FileStream *,int)) {
    unsigned n=0;
    while (node) {
        StreamNode *next=node->next;
        int special=(node->stream->flags&0x4800)!=0;
        if (special || node->index>=first) {
            close(node->stream,special || node->index>=3);
            ++n;
        }
        node=next;
    }
    return n;
}

/* 00437b25 close_extra_streams */
unsigned close_extra_streams(StreamNode *node,void (*close)(FileStream *,int)) {
    return close_streams(node,3,close);
}

/* 00437b19 cleanup_streams */
void cleanup_streams(StreamNode *node,void (*close)(FileStream *,int),void (*done)(void)) {
    close_streams(node,0,close);
    done();
}

/* 0043783e enable_threading */
void enable_threading(Gates *g, Threads *r,Thread *main_thread) {
    g->bootstrap=(Gate){g->create(),1,0,0};
    register_thread(r,main_thread->id,main_thread);
    r->set(r->slot,main_thread);
}

/* 00437957 disable_threading */
void disable_threading(Gates *g, Threads *r,void (*release)(uint32_t)) {
    destroy_gate(g,&g->heap);
    destroy_gate(g,&g->other);
    destroy_gate(g,&g->table);
    for (int i=0;i<16;++i) destroy_gate(g,&g->files[i]);
    destroy_gate(g,&g->signal);
    free_thread_list(r->entries);
    r->entries=NULL;
    destroy_gate(g,&g->output);
    destroy_gate(g,&g->bootstrap);
    free_tls(&r->slot,release);
}

/* 004379c2 duplicate_command */
char *duplicate_command(const char *s) {
    size_t n=strlen(s)+1;
    char *copy=malloc(n);
    if (copy) memcpy(copy,s,n);
    return copy;
}

typedef struct {
    uint8_t state, priority;
    void (*call)(void);
} Initializer;

/* 00437a08 run_initializers */
void run_initializers(Initializer init[5], unsigned limit) {
    for (;;) {
        Initializer *next=NULL;
        for (unsigned i=0;i<5;++i)
            if (init[i].state!=2 && init[i].priority<=(next ? next->priority:limit)) next=&init[i];
        if (!next) return;
        if (next->call) next->call();
        next->state=2;
    }
}

/* 00437a53 run_finalizers */
void run_finalizers(Initializer fini[2],unsigned low,unsigned high) {
    for (;;) {
        Initializer *next=NULL;
        for (unsigned i=0;i<2;++i)
            if (fini[i].state!=2 && fini[i].priority>=(next ? next->priority:low)) next=&fini[i];
        if (!next) return;
        if (next->priority <= high && next->call) next->call();
        next->state=2;
    }
}

/* 004369f1 launch_runtime */
int launch_runtime(Initializer init[5],void (*setup)(void),const char *line,
                   uint32_t module,int (*entry)(uint32_t,uint32_t,char *,int),
                   void (*finish)(int)) {
    run_initializers(init,1);
    setup();
    char *cmd=duplicate_command(line);
    if (!cmd) return -1;
    char *args=cmd;
    if (*args=='"') {
        ++args;
        while (*args && *args!='"') ++args;
        if (*args) ++args;
    } else while (*args && !scan_space(*args)) ++args;
    while (scan_space(*args)) ++args;
    int status=entry(module,0,args,10);
    finish(status);
    free(cmd);
    return status;
}

/* One arena. Links are byte offsets in a caller-supplied word array. */
typedef struct Arena {
    struct Arena *previous,*next;
    uint32_t *data;
    uint32_t bytes, rover, allocations, free_blocks, first_free;
} Arena;
typedef struct {
    Gates *g;
    Arena *head,*cursor,*cached;
    uint32_t threshold,largest;
    int dirty;
    int (*release)(Arena *);
    void (*free_chunk)(Arena *,uint32_t);
} LateHeap;

/* 0043673e resize_chunk */
int resize_chunk(LateHeap *h,Arena *a,uint32_t offset,uint32_t size,uint32_t *shortfall) {
    uint32_t need=(size+7u)&~3u;
    if (need<size) need=UINT32_MAX;
    if (need<12) need=12;
    uint32_t *base=a->data+offset/4;
    uint32_t old=*base & ~1u;
    if (need<=old) {
        if (old-need>=12) {
            *base=need|1;
            base[need/4]=(old-need)|1;
            ++a->allocations;
            h->free_chunk(a,offset+need+4);
        }
        return 0;
    }
    while (old<need) {
        *shortfall=need-old;
        uint32_t *next=base+old/4;
        uint32_t length=next[0];
        if (length==UINT32_MAX) return 2;
        if (length&1) return 1;
        uint32_t prev_link=next[1],next_link=next[2];
        if (a->rover==offset+old) a->rover=prev_link;
        if (length>=*shortfall && length-*shortfall>=12) {
            uint32_t rest=offset+need;
            uint32_t *split=a->data+rest/4;
            split[0]=length-*shortfall;
            split[1]=prev_link;
            split[2]=next_link;
            a->data[prev_link/4+2]=rest;
            a->data[next_link/4+1]=rest;
            *base+=*shortfall;
            h->dirty=0;
            return 0;
        }
        a->data[prev_link/4+2]=next_link;
        a->data[next_link/4+1]=prev_link;
        --a->free_blocks;
        *base+=length;
        old+=length;
        h->dirty=0;
    }
    return 0;
}

/* 00436704 expand_in_place */
void *expand_in_place(LateHeap *h,Arena *a,uint32_t payload,uint32_t size) {
    uint32_t shortfall;
    lock_heap(h->g);
    int status=resize_chunk(h,a,payload-4,size,&shortfall);
    unlock_heap(h->g);
    return status ? NULL : (void *)(a->data+payload/4);
}

/* 00437b9b exchange_threshold */
uint32_t exchange_threshold(LateHeap *h,uint32_t value) {
    lock_heap(h->g);
    uint32_t old=h->threshold;
    h->threshold=value;
    unlock_heap(h->g);
    return old;
}

/* 00437bd0 release_arena */
int release_arena(LateHeap *h,Arena *a) {
    Arena *next=a->next;
    int cursor=h->cursor==a,cached=h->cached==a;
    if (!h->release(a)) return -1;
    if (cursor) {
        h->cursor=next ? next : h->head;
        if (!next) h->largest=0;
    }
    if (cached) h->cached=NULL;
    return 0;
}

/* 00437c2e unlink_arena */
void unlink_arena(LateHeap *h,Arena *a) {
    Arena *prev=a->previous,*next=a->next;
    if (!release_arena(h,a)) {
        if (prev) prev->next=next;
        else h->head=next;
        if (next) next->previous=prev;
    }
}

/* 00437bbc trim_arenas */
int trim_arenas(LateHeap *h) {
    lock_heap(h->g);
    for (Arena *a=h->head,*next;a;a=next) {
        next=a->next;
        if (a->bytes-44==a->data[a->first_free/4]) unlink_arena(h,a);
    }
    unlock_heap(h->g);
    return 0;
}

#include <fenv.h>
typedef struct {
    unsigned char detected,present,disabled;
    unsigned (*reset)(uint16_t);
    uint16_t control;
    void (*save)(fenv_t *),(*restore)(const fenv_t *);
    void (*format)(void);
    void (*parse)(void);
} FpService;

/* 004368dc load_float_io */
void load_float_io(FpService *fp,void (*format)(void),void (*parse)(void)) {
    fp->format=format;
    fp->parse=parse;
}

/* 004368f7 save_environment */
void save_environment(fenv_t *out) {
    fegetenv(out);
    fesetenv(FE_DFL_ENV);
}

/* 004368fc restore_environment */
void restore_environment(const fenv_t *saved) {
    fesetenv(saved);
}

/* 00436900 install_fp */
unsigned install_fp(FpService *fp) {
    if (fp->present) {
        fp->save=save_environment;
        fp->restore=restore_environment;
    }
    return fp->reset(fp->control);
}

/* 00436931 reset_fp */
void reset_fp(FpService *fp) {
    if (fp->present) install_fp(fp);
}

/* 0043693b probe_fp */
void probe_fp(FpService *fp,uint16_t initial_word) {
    if (fp->detected) return;
    fp->present=0;
    unsigned version=initial_word>>8==3 ? install_fp(fp) : 0;
    if (!fp->disabled) fp->detected=fp->present=version;
}

typedef struct HandlerFrame {
    struct HandlerFrame *previous;
    int (*dispatch)(void *);
} HandlerFrame;
typedef struct {
    uint32_t action[13], exception[13];
    int active, error, resume;
    void (*invoke)(uint32_t,unsigned,unsigned);
    void (*abort_program)(void);
    void (*control)(unsigned,unsigned);
    int (*change)(int);
    FpService *fp;
    HandlerFrame *frame,*head;
} SignalRuntime;

/* 00436fdd raise_floating */
int raise_floating(SignalRuntime *r,unsigned code) {
    uint32_t action=r->action[2];
    if (action>=1 && action<=3) return -1;
    r->action[2]=2;
    r->invoke(action,2,code);
    return 0;
}

/* 00436fa4 raise_runtime_signal */
int raise_runtime_signal(SignalRuntime *r,unsigned signal) {
    if (signal<1 || signal>12) return -1;
    if (signal==2) {
        raise_floating(r,0x8c);
        return 0;
    }
    uint32_t action=r->action[signal];
    if (signal==1 && action==2) r->abort_program();
    if (action<1 || action>3) {
        r->action[signal]=2;
        r->invoke(action,signal,0);
    }
    if (!needs_console_handler(r->action[4],r->action[7]))
        remove_console_handler(&r->active,r->change);
    return 0;
}

/* 00436f9f raise_abort */
int raise_abort(SignalRuntime *r) { return raise_runtime_signal(r,1); }

/* 00436ec8 console_signal */
int console_signal(SignalRuntime *r,unsigned signal) {
    unsigned action=r->action[signal];
    raise_runtime_signal(r,signal);
    return action!=2 && action!=3;
}

/* 00436ea4 control_event */
int control_event(SignalRuntime *r,unsigned event) {
    if (event>1) return 0;
    unsigned signal=event ? 7 : 4;
    return r->action[signal] ? console_signal(r,signal) : 0;
}

/* 00437024 set_signal */
uint32_t set_signal(SignalRuntime *r,unsigned signal,uint32_t action) {
    if (signal<1 || signal>12) {
        r->error=9;
        return 3;
    }
    if (action!=2 && action!=3 && signal==2 && r->exception[signal])
        r->control(0,0x9f);
    unsigned previous=r->action[signal];
    r->action[signal]=action;
    if (needs_console_handler(r->action[4],r->action[7]))
        register_console_handler(&r->active,r->change);
    else remove_console_handler(&r->active,r->change);
    return previous;
}

/* 00437507 link_exception_frame */
void link_exception_frame(SignalRuntime *r,HandlerFrame *frame,int (*dispatch)(void *)) {
    frame->previous=r->head;
    frame->dispatch=dispatch;
    r->frame=r->head=frame;
}

/* 00437545 unlink_exception_frame */
void unlink_exception_frame(SignalRuntime *r) {
    if (r->frame) r->head=r->frame->previous;
    r->frame=NULL;
    if (needs_console_handler(r->action[4],r->action[7])) {
        remove_console_handler(&r->active,r->change);
        r->action[4]=r->action[7]=2;
    }
}

typedef struct {
    uint32_t code,flags;
    unsigned short opcode,status,tags;
    void (*diagnostic)(uint32_t);
} RuntimeException;

/* 00437154 dispatch_exception */
int dispatch_exception(SignalRuntime *r,RuntimeException *e) {
    if (!r->frame || (e->flags&7)) return 1;
    if (e->code>=0xc000008du && e->code<=0xc0000093u) {
        static const unsigned codes[]={0x82,0x83,0x86,0x81,0x84,0x8b,0x85};
        unsigned code=codes[e->code-0xc000008du];
        if (code==0x8b && (e->status&0x200)) code=0x8a;
        if (code==0x81) {
            uint16_t op=e->opcode;
            if (op==0xfad9) code=0x88;
            else if (op==0xf1d9) code=0x8e;
            else if (((op&255)==0xdb || (op&255)==0xdf) && (op&0x3000)==0x1000) code=0x8d;
            else if (!(op&1) && (op&0x3000)==0x3000 &&
                     (e->tags & (1u << (((e->status>>11)&7)*2)))) code=0x83;
        }
        r->resume=1;
        int handled=raise_floating(r,code)==0 && r->resume;
        reset_fp(r->fp);
        if (handled) e->status &= 0x7f00;
        return !handled;
    }
    for (unsigned i=1;i<=12;++i) {
        if (r->exception[i]!=e->code) continue;
        if (r->action[i]>=1 && r->action[i]<=3) break;
        r->resume=1;
        raise_runtime_signal(r,i);
        return !r->resume;
    }
    e->diagnostic(e->code);
    return 1;
}
