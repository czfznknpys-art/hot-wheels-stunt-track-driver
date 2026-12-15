#include <stdint.h>
/* Host supplies Win32 input records after filtering. */
typedef struct { unsigned ascii,scan,repeat,enhanced; } Key;
typedef struct {
    unsigned state,repeat,ascii,scan,pushed;
    int (*next_key)(Key *);
    void (*lock)(unsigned),(*unlock)(unsigned);
    unsigned (*mode)(void);
    void (*set_mode)(unsigned),(*write)(unsigned),(*redirect_write)(unsigned);
    int (*redirect_read)(void);
    void (*select)(unsigned);
} Console;

int read_key(Console *c)
{
    if (c->state==2) {
        c->state=c->repeat!=0;
        return c->scan;
    }
    if (c->state==1) {
        c->repeat--;
        if (!c->ascii) c->state=2;
        else if (!c->repeat) c->state=0;
    } else {
        Key k;
        int rc;
        do { rc=c->next_key(&k); } while (rc==0);
        if (rc<0) return -1;
        c->repeat=k.repeat-1;
        c->ascii=k.ascii;
        if (k.enhanced || !c->ascii) {
            c->scan=k.scan;
            c->ascii=0;
            c->state=2;
        } else c->state=c->repeat!=0;
    }
    return c->ascii;
}

int read_console(Console *c)
{
    if (c->pushed) {
        int ch=c->pushed;
        c->pushed=0;
        return ch;
    }
    if (c->redirect_read) { c->select(0); return c->redirect_read(); }
    c->lock(0);
    unsigned mode=c->mode();
    c->set_mode(0);
    int ch=read_key(c);
    c->set_mode(mode);
    c->unlock(0);
    return ch;
}

void write_console(Console *c,unsigned ch)
{
    if (c->redirect_write) {
        c->select(1);
        c->redirect_write(ch);
    } else {
        c->lock(1);
        c->write(ch&255);
        c->unlock(1);
    }
}

/* These two addresses are continuations following the INT3 at 437fa9.
   The debugger has already consumed the message and its 16-bit length. */
int resume_report(uint32_t **stack)
{
    *stack+=2;
    return 1;
}
