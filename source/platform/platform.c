#include "platform.h"
#include <string.h>

uint32_t game_instance(const Platform *p) { return p->instance; }
uint32_t game_window(const Platform *p) { return p->window; }

void start_window_timer(Platform *p, const PlatformHost *h) {
    p->timer=h->set_timer(p->window,1,p->interval);
    h->update(p->window);
    h->focus(p->window);
}
void destroy_window(Platform *p, const PlatformHost *h) {
    if (p->window) {
        if (p->timer) h->kill_timer(p->window,1);
        h->destroy(p->window);
    }
}
static void timer_sample(Platform *p) {
    p->sampled=p->frames;
    p->frames=0;
}
static void request_quit(Platform *p) { p->quit=1; }
static void clear_scratch(Platform *p) { memset(p->scratch,0,sizeof p->scratch); }
static void activate(Platform *p, const PlatformHost *h) {
    if (p->initialized) {
        h->reacquire();
        clear_scratch(p);
    }
    p->running=p->initialized=1;
}
static void deactivate(Platform *p) { p->running=0; }
uint32_t window_proc(Platform *p, const PlatformHost *h, const PlatformMessage *msg) {
    switch (msg->message) {
    case 0x1c: /* WM_ACTIVATEAPP */
        p->active=!!msg->wparam;
        if (p->active) activate(p,h);
        else deactivate(p);
        break;
    case 0x112: /* WM_SYSCOMMAND */
        if (!p->exiting && p->active) {
            if (msg->wparam==0xf060) {
                p->exiting=1;
                request_quit(p);
            }
            return 0;
        }
        break;
    case 0x113: timer_sample(p); break;
    }
    return h->default_proc(msg);
}
int pump_messages(Platform *p, const PlatformHost *h) {
    if (p->exiting) return 0;
    PlatformMessage m;
    while (h->peek(&m)) {
        h->translate(&m);
        h->dispatch(&m);
    }
    return 1;
}
void wait_and_pump_messages(Platform *p, const PlatformHost *h) {
    h->wait();
    pump_messages(p,h);
}
uint32_t pump_status(Platform *p, const PlatformHost *h) {
    pump_messages(p,h);
    return p->status;
}
/* LoopServices callbacks have no user-data argument. */
static Platform *bound;
static const PlatformHost *host;
void platform_bind(Platform *p, const PlatformHost *h) { bound=p; host=h; }
int platform_pump(void) { return pump_messages(bound,host); }
uint32_t platform_ticks(void) { return host->ticks(); }

static uintptr_t query_device(const InputSetup *s, uintptr_t base) {
    uintptr_t device=0;
    return s->query_device(base,&device)<0 ? 0 : device;
}
static int open_device(Platform *p, DeviceHandles *h, const InputSetup *s,
                       enum DeviceId id, uintptr_t *out) {
    uintptr_t base=0;
    const uint8_t *guid=id==PAD ? p->pad_info+4 : NULL;
    int32_t result=s->create_device(h->input,id,guid,&base);
    if (result>=0) *out=query_device(s,base);
    if (base) h->release(base);
    return result>=0 && *out;
}
static int configure(Platform *p, const InputSetup *s, enum DeviceId id, uintptr_t device) {
    return s->format(device,id)>=0 && s->cooperative(device,p->window,id==KEYBOARD?6:5)>=0;
}
static int buffered(Platform *p, DeviceHandles *h, const InputSetup *s, enum DeviceId id,
                    uintptr_t *device, uintptr_t *event) {
    if (!open_device(p,h,s,id,device) || !configure(p,s,id,*device)) return 0;
    *event=s->event();
    return *event && s->notify(*device,*event)>=0 &&
           s->buffer(*device,id==KEYBOARD?16:32)>=0 && s->acquire(*device)>=0;
}
static void remember_pad(Platform *p, const uint8_t *info) {
    memmove(p->pad_info,info,sizeof p->pad_info);
}
int init_dinput(Platform *p, Devices *d, DeviceHandles *h, const InputSetup *s) {
    const uint8_t *info=NULL;
    uint32_t flags=0;
    const PadAxis axes[2]={{-1000,1000,.35,1,.5},{-1000,1000,.35,1,.5}};
    if (s->create_input(p->instance,0x500,&h->input)<0) return 0;
    if (!buffered(p,h,s,KEYBOARD,&h->keyboard,&h->key_event) ||
        !buffered(p,h,s,MOUSE,&h->mouse,&h->mouse_event) ||
        s->first_pad(h->input,&info)<0) goto fail;
    if (!info) {
        d->enabled=0;
        h->pad=0;
        return 1;
    }
    remember_pad(p,info);
    if (!open_device(p,h,s,PAD,&h->pad) || s->capabilities(h->pad,&flags)<0) goto fail;
    if (flags&0x100) p->force_feedback=1;
    if (!configure(p,s,PAD,h->pad) || !calibrate_pad(d,1,axes,4,s->set_property) ||
        s->acquire(h->pad)<0) goto fail;
    d->enabled=0;
    for (uint32_t i=0;i<DEVICE_KEYS;++i) d->notify[i]=NULL;
    return 1;
fail:
    release_devices(d,h);
    return 0;
}

int create_main_window(Platform *p, const PlatformHost *h, const WindowSetup *w, int fullscreen) {
    uint32_t icon=w->icon(0x7f00);
    uint32_t cursor=w->cursor(0x7f00);
    uint32_t brush=w->brush(4);
    w->register_class(fullscreen?8:0x20b,p->instance,icon,cursor,brush,"SLE");
    uint32_t width=w->metric(0);
    uint32_t height=w->metric(1);
    p->window=w->create("SLE","Stunt",fullscreen?0x90080000u:0xcf0000u,width,height,p->instance);
    if (!p->window) {
        w->failure(fullscreen);
        return 0;
    }
    start_window_timer(p,h);
    return 1;
}
