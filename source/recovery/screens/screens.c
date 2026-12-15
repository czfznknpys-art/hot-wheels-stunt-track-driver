/* Screen and race services. Host callbacks supply the original platform calls.
 * Object arrays use zero based indexing except for one-based unlock flags. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../trackio/trackio.h"

typedef void (*Notify)(void);
typedef void (*Sprite)(int, int, int, unsigned);
typedef void *(*Load)(const char *);

typedef struct {
    const KeyChange *first, *next, *end;
    uint32_t due;
} ActionReplay;

void begin_changes(ActionReplay *r, const KeyChange *events, int count, DeviceClock now) {
    if (count <= 0) return;
    r->first = r->next = events;
    r->end = events + count;
    r->due = now() + events->delay;
}

void stop_changes(ActionReplay *r, int *count) {
    if (count) *count = r->first ? (int)((r->next ? r->next : r->end) - r->first) : 0;
    r->next = NULL;
}

void play_changes(ActionReplay *r, DeviceClock now,
                  void (*apply)(uint32_t, int, uint32_t)) {
    while (r->next && now() >= r->due) {
        apply(r->next->action, r->next->pressed, r->due);
        if (++r->next == r->end) {
            r->next = NULL;
            return;
        }
        r->due += r->next->delay;
    }
}

typedef struct {
    int quit, escape, protect_time, intime, skip, paused, garage, toggle;
    uint32_t tick, frames;
    int display, frame_start, frame_offset, small, short_mode, timeout, width, height, tight;
} ScreenRun;

void abort_run(ScreenRun *r) {
    r->quit = r->escape = 1;
    if (!r->protect_time) r->intime = 0;
}

typedef struct { int down, latched; } Button;
static int pressed(Button *b) {
    if (!b->down || !b->latched) return 0;
    b->latched = 0;
    return 1;
}

typedef struct {
    Button skip, escape, pause, lights, wall, toggle[2];
} ScreenKeys;

typedef struct {
    int wall, lights, wall_model, lamp[2], objects[2], wall_object, loader_status;
    int show_lights, show_wall, ready;
    int (*load)(const char *);
    void (*error)(const char *);
    int (*object)(int, int, int, int, int);
    int (*lamp_model)(int, int, int, int, int, int, int, const char *, int);
    int (*shared)(int);
    void (*set_shared)(int,int), (*group)(int,int), (*remove)(int);
    void (*basis)(int,int,int,int,int,int,int,int);
    void (*angles)(int,int,int,int);
    void (*shade)(int,int), (*mode)(int,int);
    Notify prepare;
} WallSetup;

static void place_wall(WallSetup *s, int flags) {
    s->wall_object = s->object(s->wall_model,320,160,300,flags);
    s->set_shared(s->wall_object,s->shared(s->wall_model));
    s->group(s->wall_object,1);
    s->basis(s->wall_object,0,0,256,0,-256,0,1);
    s->prepare();
}

void run_keys(ScreenRun *r, ScreenKeys *k, Notify poll, int (*pump)(void),
              Notify lights, WallSetup *g) {
    poll();
    if (!pump()) r->quit = 1;
    if (k->skip.down) r->skip = 1;
    if (k->escape.down) {
        abort_run(r);
        r->skip = 1;
    }
    if (pressed(&k->pause)) r->paused = !r->paused;
    if (pressed(&k->lights) && r->garage) lights();
    if (pressed(&k->wall) && r->garage) {
        g->show_wall = g->wall = !g->wall;
        if (g->wall) {
            place_wall(g,1024);
            g->ready = 1;
        } else {
            g->remove(g->wall_object);
        }
    }
    if (pressed(k->toggle) || pressed(k->toggle + 1)) {
        k->toggle[0].latched = k->toggle[1].latched = 0;
        r->toggle = !r->toggle;
    }
}

void run_clock(ScreenRun *r, DeviceClock now) {
    r->tick = now() / 33;
}

void run_present(const ScreenRun *r, Notify prepare, Notify redraw, Notify present) {
    if (!r->display) return;
    prepare();
    redraw();
    present();
}

void run_catchup(ScreenRun *r, DeviceClock now, Notify prepare, Notify redraw,
                 Notify present, Notify input) {
    run_clock(r, now);
    uint32_t start = r->tick;
    run_present(r, prepare, redraw, present);
    r->frames++;
    for (int i = 0; i < 6; i++) {
        run_clock(r, now);
        if ((int32_t)(r->tick - start) <= i) return;
        input();
        r->tick++;
    }
}

void enter_loop(int *a, int *b, int *c, Notify loop) {
    *a = *b = *c = 0;
    loop();
}

void end_session(Notify release, Notify sound, Notify display) {
    release();
    sound();
    display();
}

typedef struct {
    char current[256], saved[256];
    int tight, request, active, channel;
    uint32_t started;
} ScreenMusic;

void music_suspend(ScreenMusic *m, Notify stop) {
    strcpy(m->saved, m->current);
    if (m->tight) {
        stop();
        m->current[0] = 0;
        m->request = 1;
    }
}

void music_resume(ScreenMusic *m) {
    if (!m->tight) return;
    strcpy(m->current, m->saved);
    m->request = 1;
}

void music_service(ScreenMusic *m, int (*playing)(int), void (*retry)(int),
                   Notify stop, void (*prepare)(const char *),
                   int (*start)(const char *, int, int), DeviceClock now) {
    if (!m->request) {
        if (!m->active || playing(m->channel)) return;
        retry(m->channel);
        if (playing(m->channel)) {
            m->started = now();
            return;
        }
    }
    if (playing(m->channel)) stop();
    prepare(m->current);
    m->channel = start(m->current, 0, 3);
    m->started = now();
    m->request = 0;
    m->active = 1;
}

void screen_palette(uint8_t *palette, uint8_t *work, const uint8_t *rgb, int garage) {
    int from = garage ? 144 : 0;
    memset(work, 255, 768);
    memcpy(work, rgb, 240);
    for (int i = from; i < 240; i++) work[i] <<= 2;
    if (!garage) memset(work, 0, 3);
    memcpy(palette + from, work + from, 240 - from);
}

typedef struct {
    void *base, *spark, *bolt, *stuff, *menu, *menu320, *boncar, *hand;
} ScreenArt;

void *load_effect(const char *name, Load load) {
    char path[256];
    if (snprintf(path, sizeof path, "data\\%s.asp", name) >= (int)sizeof path) return NULL;
    return load(path);
}

void clear_effects(ScreenArt *a) {
    *a = (ScreenArt){0};
}

void load_effects(ScreenArt *a, int small, int tight, Load load) {
    clear_effects(a);
    a->spark = load_effect("spark", load);
    a->bolt = load_effect("bolt", load);
    a->stuff = load_effect("stuff", load);
    if (!small) {
        a->menu = load_effect("menu", load);
    } else {
        a->menu320 = load_effect("menu320", load);
    }
    if (!tight) {
        a->boncar = load_effect("boncar", load);
        a->hand = load_effect("hand", load);
    }
}

void free_effects(ScreenArt *a, void (*drop)(void *)) {
    drop(a->base);
    drop(a->spark);
    drop(a->bolt);
    drop(a->stuff);
    drop(a->menu);
    drop(a->menu320);
    drop(a->boncar);
    drop(a->hand);
    clear_effects(a);
}

int start_screens(ScreenRun *r, ScreenArt *a, Notify window,
                  int (*display)(int, int), int (*audio)(void), Notify report,
                  Notify setup, Load load, void (*bank)(const char *), Notify music) {
    r->paused = r->frames = r->display = r->quit = r->tick = 0;
    r->frame_start = r->frame_offset = r->small = r->short_mode = 0;
    r->timeout = 180000;
    r->width = 640;
    r->height = 480;
    window();
    if (!display(640, 480)) return 0;
    if (!audio()) report();
    setup();
    load_effects(a, r->small, r->tight, load);
    bank(r->tight ? "data\\menu.tid" : "data\\menu.tad");
    music();
    return 1;
}

void reset_origin(int *x, int *y, int initial_x, int initial_y) {
    *x = initial_x;
    *y = initial_y;
}

uint32_t restart_idle(DeviceClock now) {
    return now() + 60000u;
}

typedef struct { int pending, deadline, stamp; } DelayedScreen;

void screen_step(DelayedScreen *s, Notify dispatch, DeviceClock now, Notify activate) {
    dispatch();
    if (s->pending) {
        s->stamp = (int32_t)now();
        if (s->deadline < s->stamp) {
            s->pending = 0;
            activate();
        }
    }
}

typedef struct { int x, y, active, sprite, car; } WheelEntry;

int first_car(const WheelEntry *wheel, int count) {
    for (int i = 0; i < count; i++)
        if (wheel[i].active) return wheel[i].car;
    return 1;
}

typedef struct {
    WheelEntry *wheel;
    int count, pending, started, duration, sound, busy, selected;
    Notify background, objects, overlay, spawn, move, draw, release, save, finish;
    void (*play)(int);
    int image;
    Sprite icon;
    DeviceClock now;
} WheelScreen;

void show_wheel(WheelScreen *s, int kind) {
    if (kind != 6) return;
    if (s->background) s->background();
    s->objects();
    for (int i = 0; i < s->count; i++) {
        WheelEntry *e = s->wheel + i;
        if (e->active) s->icon(e->x, e->y, 15, e->sprite);
    }
    s->overlay();
    if (s->pending) {
        uint32_t end = (uint32_t)s->started + s->duration;
        if (s->now() < end) {
            if (s->sound) {
                s->play(5);
                s->sound = 0;
            }
            if (s->now() + 2500u < end) s->spawn();
            s->move();
            s->draw();
        } else {
            s->release();
            s->image = 0;
            s->wheel[s->selected].active = 1;
            s->busy = 0;
            s->save();
            s->selected = -1;
            s->pending = 0;
        }
    }
    s->finish();
}

typedef struct {
    int scene, primary, transient, secondary, *counter, *kind;
    Notify enter, dispatch, palette, present, pump, input, music, service;
} WheelSession;

static void release_clicks(WheelSession *p) {
    p->primary = p->transient = p->secondary = 0;
}

void timed_wheel(WheelScreen *s, WheelSession *p, int scene, uint32_t duration) {
    int previous = p->scene;
    p->scene = scene;
    release_clicks(p);
    p->enter();
    release_clicks(p);
    p->counter[p->scene] = -10;
    p->dispatch();
    p->counter[p->scene] = -10;
    p->palette();
    p->present();
    uint32_t end = s->now() + duration;
    while (s->now() < end) {
        p->pump();
        p->input();
        p->music();
        p->service();
        show_wheel(s, p->kind[p->scene]);
        p->present();
        release_clicks(p);
    }
    p->scene = previous;
    s->pending = 0;
}

typedef struct {
    int frame, initial, action, width, height, kind, scene;
    uint8_t *pixels;
} ScreenItem;

static void reset_item(ScreenItem *item) {
    item->frame = item->initial = item->action = 0;
}

void unlock_course(ScreenItem *items, int id, int *enabled, int *saved,
                   void (*write_flags)(const int *, size_t)) {
    reset_item(items + id - 1);
    enabled[id] = saved[id] = 1;
    write_flags(saved + 1, 28);
}

void clear_special(ScreenItem *items, int count, int *enabled) {
    for (int id = 1; id <= count; id++) {
        if (enabled[id] && (id == 3 || id == 6)) {
            enabled[id] = 0;
            reset_item(items + id - 1);
        }
    }
}

void cursor_sprite(const unsigned *sprites, float x, float y, Sprite draw) {
    if (sprites) draw((int)x, (int)y, 15, sprites[0]);
}

char *menu_path(char path[256], const char *directory, const char *name) {
    int n = snprintf(path, 256, "%s%s", directory, name);
    return n >= 0 && n < 256 ? path : NULL;
}

static void load_once(void **slot, const char *directory, const char *name,
                      Load load, void (*error)(const char *), const char *message) {
    char path[256];
    if (*slot) return;
    if (menu_path(path, directory, name)) *slot = load(path);
    if (!*slot) error(message);
}

void load_border(void **slot, const char *directory, Load load, void (*error)(const char *)) {
    load_once(slot, directory, "thmnl.asp", load, error, "Couldn't Load Border");
}

void load_glow(void **slot, const char *directory, Load load, void (*error)(const char *)) {
    load_once(slot, directory, "glight.asp", load, error, "Couldn't Load glight");
}

void allocate_thumbnails(ScreenItem *items, int count, Notify service) {
    for (int i = 0; i < count; i++) {
        ScreenItem *item = items + i;
        service();
        if (!item->pixels && item->kind == 4) {
            service();
            item->pixels = malloc((size_t)item->width * item->height);
            if (item->pixels) item->pixels[0] = 0;
        }
    }
}

/* The original x87 helper truncates each positive half pixel toward zero. */
void thumbnail(uint8_t *dest, const uint8_t *frame, int stride) {
    for (int y = 180; y < 480; y += 2) {
        for (int x = 0; x < 192; x++) dest[x] = frame[640*y + 100 + x*5/2];
        dest += stride;
    }
}

typedef struct {
    Notify service, draw_pieces;
    FILE *(*open)(const char *,const char *);
    void (*append)(int);
    void (*release)(uint32_t);
    struct PreviewTrack *track;
    void (*background)(int);
    Sprite light;
    uint8_t *frame;
} Preview;

typedef struct PreviewTrack {
    uint32_t pieces[256][4];
    int count, orientation, variant_count, *variants;
    int x, y, offset_x, offset_y, origin_x, origin_y;
} PreviewTrack;

static void read_preview(const Preview *p, const char *name) {
    FILE *stream = p->open(name,"rt");
    PreviewTrack *t = p->track;
    for (int i=0; i<t->count; i++) p->release(t->pieces[i][0]);
    memset(t->pieces,0,sizeof t->pieces);
    t->orientation = 0;
    for (int i=0; i<t->variant_count; i++) t->variants[i] = 0;
    t->offset_x = t->offset_y = t->count = 0;
    reset_origin(&t->x,&t->y,t->origin_x,t->origin_y);
    if (stream) {
        char line[80];
        while (fgets(line,sizeof line,stream)) p->append(atoi(line));
        fclose(stream);
    }
}

void render_previews(ScreenItem *items, int count, const Preview *p) {
    for (int i = 0; i < count; i++) {
        ScreenItem *item = items + i;
        p->service();
        if (!item->pixels || item->kind != 4 || item->width < 192 || item->height < 150) continue;
        char name[64];
        snprintf(name, sizeof name, "saves\\track%d.dat", i);
        read_preview(p,name);
        p->service();
        memset(p->frame, 0, 640*480);
        p->background(item->scene);
        p->draw_pieces();
        if (p->light) {
            p->light(106, 240, 15, 0);
            p->light(318, 240, 15, 1);
            p->light(532, 240, 15, 2);
        }
        thumbnail(item->pixels, p->frame, item->width);
    }
}

void setup_previews(ScreenItem *items, int count, const Preview *p) {
    allocate_thumbnails(items, count, p->service);
    p->service();
    render_previews(items, count, p);
}

#include <stdarg.h>
static void line_text(Sprite glyph, int x, int y, int color, const char *format, ...) {
    va_list args;
    char text[256];
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    for (const char *p = text; *p; p++, x += 8) glyph(x, y, color, (unsigned char)*p);
}

typedef struct {
    int magnitude, duration, direction;
    int softer, stronger, shorter, longer;
    Button rotate;
} ForceDebug;

void tune_force(ForceDebug *f, Sprite glyph) {
    if (f->softer && f->magnitude != 5) f->magnitude -= 500;
    if (f->stronger) f->magnitude += 500;
    if (f->shorter && f->duration != 5) f->duration -= 500;
    if (f->longer) f->duration += 500;
    if (pressed(&f->rotate)) f->direction += 90;
    if (f->direction > 360) f->direction = 0;
    line_text(glyph, 0, 472, 15, "Mag:%d Dur:%d Dir:%d", f->magnitude, f->duration, f->direction);
}

typedef struct {
    int track, seconds, records[13][10];
    Button set[3], next, less, more;
    int up, down;
} TimesDebug;

void tune_times(TimesDebug *t, Sprite glyph, void (*save)(const void *, size_t)) {
    int *r = t->records[t->track];
    line_text(glyph, 0, 472, 15,
              "Track:%d Seconds:%d CurrentGold:%d CurrentSilver:%d CurrentBronze:%d",
              t->track, t->seconds, r[0], r[2], r[4]);
    for (int i = 0; i < 3; i++) {
        if (pressed(t->set+i)) {
            r[i*2] = t->seconds;
            save(t->records, 480);
        }
    }
    if (pressed(&t->next) && ++t->track > 12) t->track = 0;
    if (t->up) t->seconds++;
    if (t->down) t->seconds--;
    if (pressed(&t->less)) t->seconds--;
    if (pressed(&t->more)) t->seconds++;
    if (t->down) t->seconds--; /* Second held-key test at the end of the routine. */
}

void object_line(Sprite glyph, int a, int b, int c, int d, int count) {
    line_text(glyph, 0, 472, 15, "%d %d %d %d objects:%d", a,b,c,d,count);
}

void stats_line(Sprite glyph, int intime, int seconds, int time, int tricks,
                int crashes, int a, int b, int orientation) {
    line_text(glyph, 0, 0, 15, "intime:%d sec:%d time:%d tricks:%d crashes:%d %d %d %d or:%d",
              intime, seconds, time, tricks, crashes, a, b, 18, orientation);
}

void memory_line(Sprite glyph, uint32_t bytes, int tight, int disc, int score,
                 int speed, int small, int short_mode) {
    line_text(glyph, 0, 472, 255, "ram:%d ramtight:%d cdtight:%d cdscore:%d bs:%d 320:%d 200:%d",
              (int)(bytes / 1024000), tight, disc, score, speed, small, short_mode);
}

void cursor_line(Sprite glyph, float x, float y) {
    line_text(glyph, 0, 0, 15, "%fx%f", x, y);
}

void times_list(Sprite glyph, const int *records, int track, int count) {
    for (int i = 0; i < count; i++)
        line_text(glyph, 0, 20 + i*10, 255, "Time(%d):%d", i, records[track*10 + i*2]);
}

void speed_line(Sprite glyph, int speed) {
    line_text(glyph, 624, 0, 255, "%d", speed);
}

void size_notice(Sprite glyph, int *visible, uint32_t start, uint32_t delay,
                 DeviceClock now, int width, int height) {
    if (now() < start + delay) line_text(glyph, 8, 8, 15, "%dx%d", width, height);
    else *visible = 0;
}

typedef struct {
    Button keys[2];
    int mouse[3];
    Notify black, poll, sound, backdrop, present, restore;
    uint8_t *frame;
    void (*palette)(const uint8_t *);
    const uint8_t *credits, *current;
    Sprite glyph;
} VersionScreen;

static void switch_palette(VersionScreen *s, const uint8_t *colors) {
    if (s->frame) memset(s->frame,0,640*480);
    s->black();
    s->present();
    s->palette(colors);
}

void version_screen(VersionScreen *s, const char *version) {
    switch_palette(s,s->credits);
    for (;;) {
        s->poll();
        s->sound();
        if (pressed(s->keys) || pressed(s->keys + 1) || s->mouse[0] || s->mouse[1] || s->mouse[2]) {
            s->keys[0].latched = s->keys[1].latched = 0;
            switch_palette(s,s->current);
            if (s->restore) s->restore();
            s->present();
            return;
        }
        if (s->backdrop) s->backdrop();
        line_text(s->glyph, 0, 472, 15, "%s", version);
        s->present();
    }
}

int measure_display(uint8_t *frame, int *small, int *short_mode, DeviceClock now,
                    Notify service, void (*blit)(const uint8_t *), Notify present,
                    void (*move)(void *, const void *, size_t)) {
    const size_t size = 640 * 480;
    uint8_t *scratch = malloc(size);
    if (!scratch) return -1;
    uint32_t begin = now();
    for (int i = 0; i < 100; i++) {
        memset(scratch, 0, size);
        memset(frame, 0, size);
        memcpy(scratch, frame, size);
        move(scratch, frame, size);
        service();
    }
    uint32_t elapsed = now() - begin;
    begin = now();
    for (int i = 0; i < 100; i++) {
        blit(scratch);
        present();
        service();
    }
    int score = (int32_t)(elapsed + now() - begin) / 500;
    if (score > 8) {
        *short_mode = 0;
        *small = 1;
    }
    free(scratch);
    return score;
}

void garage_setup(WallSetup *s, int garage) {
    if (garage != 1) return;
    s->wall = s->show_wall;
    s->lights = s->show_lights;
    s->wall_model = s->load("data\\walls");
    if (s->wall_model < 0)
        s->error(s->wall_model == -1 ? "Bad Wall Filename or Path" :
                 s->loader_status == -2 ? "No Memory Left in Model Loader" : "Model Loader Error");
    if (s->wall) place_wall(s,0x418);
    for (int i = 0; i < 2; i++)
        s->lamp[i] = s->lamp_model(i ? 18 : -18, 8, 30, 120, 300, 3, 7, "DATA\\LIGHTS.BMP", 64);
    if (!s->lights) return;
    for (int i = 0; i < 2; i++) s->objects[i] = s->object(s->lamp[i], 320, 360, 210, 0);
    for (int i=0; i<2; i++) s->angles(s->objects[i],-100,0,0);
    for (int i=0; i<2; i++) s->shade(s->objects[i],1);
    for (int i=0; i<2; i++) s->mode(s->objects[i],1);
}

typedef struct {
    int time, tricks, crashes, seconds, intime, small, short_mode, quit, championship;
    int doubled, width, height, paused, restart, transient, track, car, course, model, tile, object;
    void (*display)(int,int), (*buffers)(int,int);
    void (*focal)(int), (*setup_track)(int), (*reservation)(int), (*controls)(int);
    void (*alpha_path)(int), (*unlock)(int);
    int (*make_tile)(int,int,int,int,int,int);
    int (*create)(int,int,int,int,int);
    void (*angles)(int,int,int,int), (*shade)(int,int), (*mode)(int,int);
    Notify music, acquire, prepare, garage, race;
} ScreenRace;

void run_session(ScreenRace *s) {
    s->time = s->tricks = s->crashes = s->seconds = s->intime = 0;
    s->doubled = s->small || s->short_mode;
    s->width = s->doubled ? 320 : 640;
    s->height = s->short_mode ? 200 : s->small ? 240 : 480;
    s->display(s->width,s->height);
    s->music();
    s->buffers(s->width,s->height);
    s->music();
    s->focal(s->short_mode ? 900 : s->small ? 950 : 1000);
    s->music();
    s->setup_track(s->track);
    s->music();
    s->acquire();
    s->reservation(0);
    s->paused = s->restart = s->transient = 0;
    s->prepare();
    s->controls(s->car);
    s->alpha_path(s->track);
    s->tile = s->make_tile(s->model,0,-1024,0,2048,800);
    s->object = s->create(s->tile,320,360,210,0);
    s->angles(s->object,800,0,0);
    s->shade(s->object,-2);
    s->mode(s->object,1);
    s->garage();
    s->music();
    s->race();
    s->width = 640;
    s->height = 480;
    s->display(s->width,s->height);
    s->quit = 0;
    if (s->championship && s->intime) s->unlock(s->course);
}
