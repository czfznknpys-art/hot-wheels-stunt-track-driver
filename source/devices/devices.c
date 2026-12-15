#include "devices.h"
#include <string.h>

#define INPUT_LOST UINT32_C(0x8007001e)

/* Reinterpret the low 32 bits without an out-of-range signed cast. */
static int32_t signed_word(uint32_t v) {
    return v<=INT32_MAX ? (int32_t)v : -1-(int32_t)(UINT32_MAX-v);
}
void buffer_keys(Devices *s, uint32_t enabled) {
    s->buffering=enabled;
    s->repeat=s->read=s->write=0;
}
void repeat_timing(Devices *s, uint32_t delay, uint32_t period) {
    s->delay=delay;
    s->period=period;
}
static void enqueue(Devices *s, uint32_t key) {
    uint32_t next=(s->write+1)&31;
    if (next!=s->read) {
        s->queue[s->write]=key;
        s->write=next;
    }
}
uint32_t pop_key(Devices *s) {
    if (s->read==s->write) return 0;
    uint32_t key=s->queue[s->read];
    s->read=(s->read+1)&31;
    return key;
}
void bind_key(Devices *s, uint32_t key, DeviceNotify *slot) {
    if (key<DEVICE_KEYS) s->notify[key]=slot;
}
void cursor_visible(int visible, int (*show)(int)) {
    int count=show(!!visible), target=visible?0:-1;
    while (count!=target) count=show(count<target);
}
void pad_position(const Devices *s, int32_t *x, int32_t *y) {
    *x=s->x;
    *y=s->y;
}
void pad_buttons(Devices *s, uint32_t n) { s->buttons=n; }
void pad_enable(Devices *s, int enabled, int present) { s->enabled=enabled && present; }
int first_device_guid(const uint8_t *device, uint8_t *guid) {
    if (guid) memcpy(guid,device+4,16);
    return 0;
}
void start_recording(Devices *s, Motion *buf, int32_t n, uint32_t mouse, uint32_t pad, DeviceClock ticks) {
    if (n<=0 || !(mouse||pad)) return;
    s->record=s->next=buf;
    s->limit=buf+n;
    s->recorded_at=ticks();
    s->log_mouse=mouse;
    s->log_pad=pad;
    s->last_x=s->last_y=0;
}
uint32_t stop_recording(Devices *s) {
    uint32_t count=s->next ? (uint32_t)(s->next-s->record) : 0;
    s->log_mouse=s->log_pad=0;
    s->next=NULL;
    return count;
}
static void capture(Devices *s, uint32_t mouse, int32_t x, int32_t y, DeviceClock ticks) {
    *s->next++=(Motion){mouse,x,y,ticks()-s->recorded_at};
    s->recorded_at=ticks();
    if (s->next==s->limit) s->log_mouse=s->log_pad=0;
}
void start_playback(Devices *s, const Motion *buf, int32_t n, DeviceClock ticks) {
    if (n<=0) return;
    s->play=s->current=buf;
    s->end=buf+n;
    s->due=ticks()+buf->delay;
}
uint32_t stop_playback(Devices *s) {
    const Motion *p=s->current?s->current:s->end;
    uint32_t count=p ? (uint32_t)(p-s->play) : 0;
    s->play=s->current=s->end=NULL;
    return count;
}
void poll_playback(Devices *s, DeviceClock ticks) {
    while (s->current && ticks()>=s->due) {
        const Motion *m=s->current++;
        if (m->mouse) {
            s->dx=signed_word((uint32_t)s->dx+(uint32_t)m->x);
            s->dy=signed_word((uint32_t)s->dy+(uint32_t)m->y);
        } else {
            s->x=m->x;
            s->y=m->y;
        }
        if (s->current==s->end) s->current=NULL;
        else s->due+=s->current->delay;
    }
}

static void publish(Devices *s, uint32_t key, uint32_t level, uint32_t tick) {
    s->level[key]=level;
    s->latch[key]=1;
    s->stamp[key]=tick;
    if (s->notify[key] && *s->notify[key]) (*s->notify[key])(key);
}
static void pad_change(Devices *s, uint32_t key, uint32_t level, DeviceClock ticks) {
    if (s->level[key]!=level) publish(s,key,level,ticks());
}
static int read_events(const DeviceHost *h, enum DeviceId id, DeviceEvent *events, uint32_t *n) {
    *n=32;
    int32_t hr=h->read(id,events,n);
    if ((uint32_t)hr==INPUT_LOST) {
        *n=0;
        return h->acquire(id)>=0;
    }
    return hr>=0 && *n<=32;
}
int poll_devices(Devices *s, const DeviceHost *h) {
    DeviceEvent events[32];
    uint32_t n, tick=h->ticks();
    if (h->ready(MOUSE)) {
        uint32_t dx=(uint32_t)s->dx, dy=(uint32_t)s->dy;
        if (!read_events(h,MOUSE,events,&n)) return 0;
        for (uint32_t i=0;i<n;i++) {
            uint32_t off=events[i].offset, data=events[i].data;
            if (off==0) s->dx=signed_word((uint32_t)s->dx+data);
            else if (off==4) s->dy=signed_word((uint32_t)s->dy+data);
            else if (off>=12 && off<=14) publish(s,MOUSE_FIRST+off-12,(data>>7)&1,tick);
        }
        if (s->log_mouse && (dx!=(uint32_t)s->dx || dy!=(uint32_t)s->dy))
            capture(s,1,signed_word((uint32_t)s->dx-dx),signed_word((uint32_t)s->dy-dy),h->ticks);
    }
    if (s->repeat) {
        uint32_t now=h->ticks();
        s->countdown-=now-s->last_tick;
        while ((!s->countdown || s->countdown>INT32_MAX) && s->period) {
            enqueue(s,s->repeat);
            s->countdown+=s->period;
        }
        s->last_tick=now;
    }
    if (h->ready(KEYBOARD)) {
        uint32_t key=0;
        if (!read_events(h,KEYBOARD,events,&n)) return 0;
        for (uint32_t i=0;i<n;i++) {
            key=events[i].offset;
            uint32_t level=(events[i].data>>7)&1;
            if (key>=256) return 0;
            if (s->buffering) {
                if (level) enqueue(s,key);
                else if (s->repeat==key) s->repeat=0;
            }
            publish(s,key,level,h->ticks());
        }
        if (s->buffering && s->level[key]) {
            s->repeat=key;
            s->countdown=s->delay;
            s->last_tick=h->ticks();
        }
    }
    if (s->enabled) {
        PadSample pad;
        if (h->poll_pad()<0) return 0;
        int32_t hr=h->sample(&pad);
        if ((uint32_t)hr==INPUT_LOST) return h->acquire(PAD)>=0;
        if (hr<0) return 0;
        s->x=pad.x;
        pad_change(s,PAD_LEFT,s->x<=s->left,h->ticks);
        pad_change(s,PAD_RIGHT,s->x>=s->right,h->ticks);
        s->y=pad.y;
        pad_change(s,PAD_UP,s->y<=s->up,h->ticks);
        pad_change(s,PAD_DOWN,s->y>=s->down,h->ticks);
        if (s->log_pad && (s->last_x!=s->x || s->last_y!=s->y)) {
            s->last_x=s->x;
            s->last_y=s->y;
            capture(s,0,s->x,s->y,h->ticks);
        }
        for (uint32_t i=0;i<s->buttons && i<32;i++)
            pad_change(s,PAD_FIRST+i,pad.buttons[i]>>7,h->ticks);
    }
    return 1;
}

static void release_one(DeviceHandles *h, uintptr_t *handle, int acquired) {
    if (!*handle) return;
    if (acquired) h->unacquire(*handle);
    h->release(*handle);
    *handle=0;
}
static void close_one(DeviceHandles *h, uintptr_t *handle) {
    if (*handle) h->close_event(*handle);
    *handle=0;
}
void release_devices(Devices *s, DeviceHandles *h) {
    release_one(h,&h->mouse,1);
    release_one(h,&h->extra,0);
    close_one(h,&h->mouse_event);
    release_one(h,&h->keyboard,1);
    close_one(h,&h->key_event);
    if (h->pad) {
        release_one(h,&h->pad,1);
        s->enabled=0;
    }
    release_one(h,&h->input,0);
}
int acquire_devices(Devices *s, const DeviceHost *host, DeviceHandles *h) {
    if (host->acquire(KEYBOARD)<0 || host->acquire(MOUSE)<0) return 0;
    if (h->pad && host->acquire(PAD)<0) {
        release_devices(s,h);
        return 0;
    }
    memset(s->level,0,sizeof s->level);
    memset(s->latch,0,sizeof s->latch);
    return 1;
}

/* x87 returns the integer indefinite value on invalid conversion. */
static int32_t truncate_axis(long double v) {
    return v>INT32_MIN-1.L && v<INT32_MAX+1.L ? (int32_t)v : INT32_MIN;
}
/* Dead zone and saturation use FISTP qword followed by a low-word
   load. An invalid conversion therefore supplies zero here. */
static int32_t pad_property(double scale) {
    long double v=10000.L*scale;
    return v>=-0x1p63L && v<0x1p63L ? signed_word((uint32_t)(int64_t)v) : 0;
}
static void axis_limits(const PadAxis *a, int32_t *low, int32_t *high) {
    int32_t half=signed_word((uint32_t)a->high-(uint32_t)a->low)/2;
    int32_t margin=truncate_axis((long double)half*a->threshold);
    uint32_t center=(uint32_t)a->low+(uint32_t)half;
    *low=signed_word(center-(uint32_t)margin);
    *high=signed_word(center+(uint32_t)margin);
}
int calibrate_pad(Devices *s, int present, const PadAxis axes[2], uint32_t buttons, SetPadProperty set) {
    if (!present) return 0;
    for (uint32_t i=0;i<2;i++) {
        PadProperty p={24,16,4*i,1,axes[i].low,axes[i].high};
        if (set(4,&p)<0) return 0;
    }
    for (uint32_t i=0;i<2;i++) {
        PadProperty p={20,16,4*i,1,pad_property(axes[i].dead_zone),0};
        if (set(5,&p)<0) return 0;
        p.value=pad_property(axes[i].saturation);
        if (set(6,&p)<0) return 0;
    }
    axis_limits(&axes[0],&s->left,&s->right);
    axis_limits(&axes[1],&s->up,&s->down);
    s->buttons=buttons;
    return 1;
}
