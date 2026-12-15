/* Disc and gameplay transitions for STUNT.EXE. All file paths in this module
 * are original DOS paths. The host supplies files and device services. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "../../race/race.h"

typedef void (*Notify)(void);
typedef uint32_t (*Ticks)(void);
typedef void (*Drop)(void *);

typedef struct {
    void *objects[256];
    int geometry[256][3], count, orientation, pan_x, pan_y, x, y;
    int *variants, choices;
} EditorStorage;

void release_pieces(EditorStorage *s, Drop release) {
    for (int i=0; i<s->count; i++) release(s->objects[i]);
    memset(s->objects, 0, sizeof s->objects);
    memset(s->geometry, 0, sizeof s->geometry);
}

void clear_layout(EditorStorage *s, Drop release, int x, int y) {
    release_pieces(s, release);
    s->orientation = 0;
    for (int i=0; i<s->choices; i++) s->variants[i] = 0;
    s->pan_x = s->pan_y = s->count = 0;
    s->x = x;
    s->y = y;
}

typedef struct {
    int click, action, secondary, *selection;
    Notify dispatch, palette, present;
} PageRefresh;

void redraw_screen(PageRefresh *page) {
    page->click = page->action = page->secondary = 0;
    *page->selection = -10;
    page->dispatch();
    *page->selection = -10;
    page->palette();
    page->present();
}

void blank_screen(uint8_t *pixels, Notify black, Notify present) {
    if (pixels) memset(pixels, 0, 640*480);
    black();
    present();
}

typedef struct {
    int enabled, burst, sparks, score, busy, sound, pending, wheel_busy;
    int selected, wheel_count, (*wheel)[5], placement[3];
    int tight, car, course, race_id, music_dirty;
    char music[256], backup[256];
    const char *root;
    void *wheel_image;
    Race *race;
    Drop drop;
    void (*save)(const void *, size_t);
    void (*setup)(int);
    Notify stop_music, service, black, present, unload;
    void (*run)(int,int);
    Notify acquire, reload;
    uint8_t *frame;
    int wheel_id;
    void (*center)(int, int);
    void (*bank)(const char *);
    void (*menu)(const char *);
} RaceTransition;

void menu_to_race(RaceTransition *s, int id) {
    Race *r = s->race;
    char path[512];
    s->enabled = s->burst = s->sparks = s->score = 0;
    s->busy = s->sound = s->pending = 0;
    s->drop(s->wheel_image);
    s->wheel_image = NULL;
    s->wheel_busy = 0;
    if (s->selected >= 0 && s->selected < s->wheel_count) s->wheel[s->selected][2] = 1;
    s->save(s->wheel, s->wheel_count * sizeof *s->wheel);
    s->selected = -1;
    memset(s->placement, 0, sizeof s->placement);
    s->setup(id);
    strcpy(s->backup, s->music);
    if (s->tight) {
        s->stop_music();
        s->music[0] = 0;
        s->music_dirty = 1;
    }
    s->service();
    const char *ext = s->tight ? ".tid" : ".tad";
    snprintf(path, sizeof path, "%s\\car%02d%s", s->root, s->car + 1, ext);
    s->bank(path);
    snprintf(path, sizeof path, "%s%s", r->track_name, ext);
    s->bank(path);
    s->service();
    blank_screen(s->frame,s->black,s->present);
    if (s->tight) s->unload();
    s->race_id = id ? id : s->course + 8;
    s->center(320,240);
    s->run(id,s->wheel_id);
    s->center(320,240);
    snprintf(path, sizeof path, "%s\\menu%s", s->root, ext);
    s->menu(path);
    if (r->result_tricks < 0) r->result_tricks = 0;
    if (r->result_tricks > 500) r->result_tricks = 500;
    if (r->seconds > 598) r->seconds = 599;
    if (r->seconds < 0) r->seconds = 0;
    if (r->result_tricks >= 50) {
        s->burst = r->result_tricks / 2;
        s->pending = s->sparks = s->score = 1;
    }
    s->acquire();
    if (s->tight) s->reload();
    if (s->tight) {
        strcpy(s->music, s->backup);
        s->music_dirty = 1;
    }
}

void memory_units(uint32_t available, uint32_t total, uint32_t *free_units, uint32_t *units) {
    *units = total / 1024000u;
    *free_units = available / 1024000u;
}

long double scaled_rand(float origin, float range, int (*next)(void)) {
    return (long double)next() * range / 32768.0L + origin;
}

typedef struct {
    const char *root;
    uint32_t next_poll;
    Ticks ticks;
    void *(*open)(const char *);
    Drop close;
    void (*read)(void *, void *, unsigned);
    void (*seed)(uint32_t);
    Notify pump, input, present, cleanup, blank;
    void *icon;
    const char *menu_dir;
    void (*read_palette)(const char *,uint8_t *);
    void (*use_palette)(const uint8_t *);
    void (*icon_error)(const char *);
    void *(*load_icon)(const char *);
    void (*draw_icon)(int,int,int,void *);
    Drop release;
    int quit, escape, edge;
} MediaDisc;

static void *open_house(MediaDisc *d) {
    char path[512];
    snprintf(path,sizeof path,"%s\\hous.jam", d->root);
    return d->open(path);
}

int disc_present(MediaDisc *d) {
    if (d->ticks() <= d->next_poll) return 0;
    d->next_poll = d->ticks() + 1000;
    void *file = open_house(d);
    if (!file) return 0;
    d->close(file);
    return 1;
}

void wait_for_disc(MediaDisc *d) {
    if (!d->icon) {
        uint8_t colors[768] = {0};
        char path[512];
        snprintf(path,sizeof path,"%scdicon.asp",d->menu_dir);
        d->icon = d->load_icon(path);
        d->read_palette(path,colors);
        d->use_palette(colors);
        if (!d->icon) {
            d->icon_error(path);
            return;
        }
    }
    while (!disc_present(d)) {
        d->pump();
        d->input();
        if (d->edge && d->escape) {
            d->quit = 1;
            d->edge = 0;
        }
        if (d->quit) break;
        d->draw_icon(320,240,15,d->icon);
        d->present();
    }
    d->release(d->icon);
    d->icon = NULL;
    d->cleanup();
}

uint32_t disc_speed(MediaDisc *d) {
    d->seed(d->ticks());
    void *file = open_house(d);
    if (!file) {
        wait_for_disc(d);
        d->blank();
        d->present();
        return 0;
    }
    unsigned size = 614400;
    void *buffer = malloc(size);
    if (!buffer) {
        d->close(file);
        return 0;
    }
    uint32_t start = d->ticks();
    d->read(file,buffer,size);
    uint32_t elapsed = d->ticks() - start;
    d->close(file);
    free(buffer);
    return elapsed;
}

typedef struct {
    int disc, display, small, crop;
    FILE *(*open)(const char *,const char *);
} Benchmarks;

/* The second config field is read but does not replace the current display
 * benchmark. A negative disc score forces a rewrite followed by a fresh read.
 * Close streams exactly once even when repairing a damaged file. */
int config_scores(Benchmarks *s, int rewrite) {
    const char *name = "saves\\config.dat";
    int repair = 0;
    do {
        FILE *f = rewrite ? NULL : s->open(name,"rt");
        if (f) {
            char line[80] = {0};
            if (!fgets(line,sizeof line,f)) line[0] = 0;
            int disc = atoi(line);
            if (disc >= 0) {
                s->disc = disc;
                for (int i=1; i<4; i++) {
                    /* The original reused the 80-byte buffer at EOF. */
                    if (!fgets(line,sizeof line,f) && ferror(f)) break;
                    if (i == 2) s->small = atoi(line);
                    if (i == 3) s->crop = atoi(line);
                }
                fclose(f);
                return 1;
            }
            fclose(f);
            if (repair) return 0;
            repair = 1;
        }
        f = s->open(name,"wt");
        if (!f) return 0;
        int values[4] = {s->disc, s->display, s->small, s->crop};
        int ok = 1;
        for (int i=0; i<4; i++) {
            if (fprintf(f,"%d\n",values[i]) < 0) ok = 0;
        }
        if (fclose(f) || !ok) return 0;
        if (!repair) return 1;
    } while (repair);
    return 0;
}

typedef struct {
    const char *name;
    void *sprite, *preview;
    int frames;
} PageButton;

typedef struct {
    const char *background, *mask;
    PageButton *buttons;
    unsigned bytes, count;
    void *colors, *map, *pixels;
    int width, height;
} MenuPage;

enum {
    CREDIT_COLORS, BALL, BARS, SCRATCH, CREDITS, FIREWORKS, BORDER, CARS, MOUSE,
    FONT, LARGE_TRICK, SMALL_TRICK, CRASH, TIMES, GRAND, GLOW, SHARED_COUNT
};

typedef struct {
    MenuPage pages[9];
    void *shared[SHARED_COUNT];
    int car_count, car_bytes;
    int grand_width, grand_height, font_width, font_height;
    int frames[SHARED_COUNT];
    const char *directory;
    Notify service;
    void *(*image)(const char *, int *, int *);
    void (*palette)(const char *, void *);
    void *(*sprite)(const char *, int *, int *, int *);
    Drop release;
    void (*error)(const char *);
} MenuSet;

static int asset_path(const MenuSet *m, char *path, const char *name) {
    return snprintf(path,256,"%s%s",m->directory,name) < 256;
}

int load_menu_set(MenuSet *m) {
    char path[256];
    int w, h;
    m->shared[SCRATCH] = malloc(640*480);
    if (!m->shared[SCRATCH]) return 0;
    for (int i=0; i<9; i++) {
        MenuPage *p = m->pages+i;
        m->service();
        p->count = p->bytes / 88;
        if (!*p->background) continue;
        p->colors = malloc(768);
        if (!p->colors) return 0;
        if (*p->mask) {
            if (!asset_path(m,path,p->mask)) return 0;
            p->map = m->image(path,&w,&h);
            if (!p->map) m->error(path);
        }
        if (!asset_path(m,path,p->background)) return 0;
        p->pixels = m->image(path,&p->width,&p->height);
        m->palette(path,p->colors);
        if (!p->pixels) m->error(path);
    }
    for (int i=0; i<9; i++) {
        MenuPage *p = m->pages+i;
        m->service();
        for (unsigned j=0; j<p->count; j++) {
            PageButton *b = p->buttons+j;
            if (!*b->name) continue;
            if (!asset_path(m,path,b->name)) return 0;
            b->sprite = m->sprite(path,&b->frames,&w,&h);
            if (!b->sprite) m->error(path);
        }
    }
    if (!m->shared[CREDIT_COLORS]) m->shared[CREDIT_COLORS] = malloc(768);
    if (!m->shared[CREDIT_COLORS]) return 0;
    if (!asset_path(m,path,"credits.pcx")) return 0;
    m->shared[CREDITS] = m->image(path,&w,&h);
    if (!m->shared[CREDITS]) m->error(path);
    m->palette(path,m->shared[CREDIT_COLORS]);
    static const struct { int slot; const char *name; } banks[] = {
        {GRAND,"grandnum.asp"},{BALL,"ball.asp"},{TIMES,"times.asp"},
        {SMALL_TRICK,"tricks.asp"},{FIREWORKS,"fworks.asp"},{BARS,"bars.asp"},
        {CRASH,"crashs.asp"},{LARGE_TRICK,"tricke.asp"},{FONT,"con_fon.asp"},
        {CARS,"selcars.asp"},{MOUSE,"mouse.asp"}
    };
    for (size_t i=0; i<sizeof banks/sizeof *banks; i++) {
        int slot=banks[i].slot;
        if (!asset_path(m,path,banks[i].name)) return 0;
        if (slot == CARS) m->car_count = m->car_bytes / 20;
        if (slot != BALL) m->service();
        m->shared[slot] = m->sprite(path,m->frames+slot,&w,&h);
        if (!m->shared[slot]) m->error(path);
        else if (slot == GRAND) {
            m->grand_width = w;
            m->grand_height = h;
        } else if (slot == FONT) {
            m->font_width = w;
            m->font_height = h;
        }
    }
    return 1;
}

static void release_slot(MenuSet *m, void **slot) {
    if (!*slot) return;
    m->release(*slot);
    *slot = NULL;
}

void release_menu_set(MenuSet *m) {
    for (int i=0; i<9; i++) {
        MenuPage *p = m->pages+i;
        for (unsigned j=0; j<p->count; j++) {
            release_slot(m,&p->buttons[j].sprite);
            release_slot(m,&p->buttons[j].preview);
        }
    }
    for (int i=0; i<SHARED_COUNT; i++) release_slot(m,m->shared+i);
    for (int i=0; i<9; i++) {
        MenuPage *p = m->pages+i;
        release_slot(m,&p->colors);
        release_slot(m,&p->map);
        release_slot(m,&p->pixels);
    }
}

typedef struct {
    Benchmarks *scores;
    MediaDisc *disc;
    MenuSet *menus;
    PageRefresh *refresh;
    int tight, slow, lights, walls, tracks;
    uint32_t total_bytes;
    uint8_t glyphs[256][64];
    const uint8_t *font;
    int (*input)(int);
    void (*buttons)(int), (*enable)(int), (*effect)(int);
    Notify hide_cursor, fail, benchmark;
    void (*film)(const char *,const char *);
    void (*load_save)(const char *,size_t);
} FrontEnd;

int start_front_end(FrontEnd *s) {
    MediaDisc *d = s->disc;
    Benchmarks *b = s->scores;
    if (!s->input(1)) {
        s->fail();
        return 0;
    }
    s->buttons(4);
    s->enable(1);
    s->effect(2);
    s->effect(1);
    s->effect(5);
    d->seed(d->ticks());
    s->tracks = 6;
    s->hide_cursor();
    if (!*d->root) d->root = "data";
    s->menus->directory = "menudata\\";
    d->menu_dir = s->menus->directory;
    s->benchmark();
    s->tight = s->total_bytes / 1024000 < 20;
    b->disc = disc_speed(d);
    if (d->quit) return 0;
    config_scores(b,0);
    s->slow = b->disc > 800;
    if (!load_menu_set(s->menus)) return 0;
    memcpy(s->glyphs,s->font,sizeof s->glyphs);
    char movie[512];
    snprintf(movie,sizeof movie,"%s\\intro.jam",d->root);
    s->film(movie,s->tight || s->slow ? "data\\intro.sig" : "data\\intro.sag");
    s->load_save("saves\\wheel.dat",s->menus->car_bytes);
    s->load_save("saves\\times.dat",480);
    redraw_screen(s->refresh);
    if (b->display < 5) s->lights = 1;
    if (b->display < 7) s->walls = 1;
    s->load_save("saves\\onoff.dat",28);
    return 1;
}

void copy_indexed_rows(int x, int y, const uint8_t *src, int width, int height, uint8_t *dest, int pitch) {
    for (int row=0; row<height; row++)
        memcpy(dest+(row+y)*pitch+x,src+row*pitch,width);
}

void mirror_rows(int x, int y, const uint8_t *src, int width, int height, uint8_t *dest, int pitch) {
    for (int row=0; row<height; row++)
        for (int col=0; col<width; col++)
            dest[(row+y)*pitch+x+col] = src[row*pitch+width-1-col];
}

typedef struct {
    int flags, duration, gain, trigger, axes, axis[2], direction[2];
    int size, envelope_size;
    int magnitude, period, fade, bytes;
} ForceParams;

typedef struct {
    int enabled;
    void *effects[6];
    int (*enumerate)(int);
    int (*create)(int,const ForceParams *,void **);
    Drop release;
    Notify error;
    void (*parameters)(void *,const ForceParams *,unsigned);
    int (*start)(void *,int,int);
} Feedback;

int make_feedback(Feedback *f, int id) {
    if (!f->enabled) return 0;
    if (id != 1 && id != 2 && id != 5) return 1;
    if (f->enumerate(id == 1 ? 1 : 3) < 0) {
        f->error();
        return 0;
    }
    if (f->effects[id]) {
        f->release(f->effects[id]);
        f->effects[id] = NULL;
    }
    ForceParams p = {.size=52,.gain=10000,.trigger=-1,.magnitude=10000,.axis={0,4}};
    if (id == 1) {
        p.flags=0x22;
        p.duration=200000;
        p.axes=2;
        p.bytes=4;
    } else {
        p.flags=0x12;
        p.envelope_size=20;
        p.duration=p.fade=1000000;
        p.period=100000;
        p.axes=1;
        p.bytes=16;
    }
    if (f->create(id,&p,&f->effects[id]) < 0) {
        f->error();
        return 0;
    }
    return 1;
}

int play_feedback(Feedback *f, unsigned id, int duration, int value, int strength) {
    if (!f->enabled) return 0;
    if (id != 1 && id != 2 && id != 5) return 1;
    void *effect=f->effects[id];
    if (!effect) return 1;
    ForceParams p = {.size=52,.duration=duration};
    if (id == 1) {
        p.flags=0x22;
        p.axes=2;
        p.direction[0]=strength*100;
        p.magnitude=value;
        p.bytes=4;
        f->parameters(effect,&p,0x141);
    } else if (id == 5) {
        p.magnitude=value;
        p.bytes=16;
        p.period=100000;
        f->parameters(effect,&p,1);
    }
    int status=f->start(effect,1,0);
    return id == 1 || status >= 0;
}

void reset_air(Race *r, Notify reset) {
    reset();
    r->air_active = 0;
    r->air_time = (int32_t)((uint32_t)r->clock_ms - 10000u);
}

void spin_delay(uint32_t duration, Ticks now) {
    int32_t end = (int32_t)(now()+duration);
    while ((int32_t)now() < end) {}
}

typedef struct {
    const uint8_t *sequence;
    const int *lookup, *frame, *secondary;
    int index, steps, last;
} TrackCursor;

int advance_sequence(Race *r, TrackCursor *s) {
    unsigned event=s->sequence[s->index++];
    s->steps++;
    if (event & 128) {
        s->index=0;
        r->end=1;
    }
    int piece=s->lookup[event & 31];
    r->frame=s->frame[piece];
    s->last=s->secondary[piece];
    return event >> 7;
}

typedef struct {
    Ticks now;
    Notify audio, draw, palette, reset, keys, input, engine;
    int (*sound)(void);
    int (*read)(int, int);
    void (*cue)(int);
    const int (*track)[12];
    int paused;
} SequenceHost;

void recover_crash(Race *r, SequenceHost *h) {
    int32_t due=(int32_t)(h->now()+33);
    while (r->crashed) {
        if ((int32_t)h->now() > due) {
            r->active_sound=h->sound();
            race_impact(r);
            if (++r->crash_frame > 60) r->crash_frame=r->yaw=r->crashed=0;
            h->audio();
            r->elapsed_ms += 33;
            due=(int32_t)(h->now()+33);
        }
        h->draw();
    }
    r->start_flag=0;
    if (r->demo) {
        r->expired=1;
        return;
    }
    if (r->missed) {
        int end=0;
        do {
            if ((int32_t)h->now() > due) {
                due=(int32_t)(h->now()+50);
                end=!h->read(r->frame++,r->mode == 1);
                h->palette();
                h->draw();
                r->elapsed_ms += 100;
                h->audio();
            }
            const int *record=h->track[r->frame-2];
            if (record[6] == 15 || record[5] <= 330) end=1;
        } while (!end);
        h->reset();
        for (int i=1; i<10; i++) {
            while ((int32_t)h->now() <= due) {}
            r->elapsed_ms += 50;
            due=(int32_t)(h->now()+50);
            h->palette();
            h->draw();
        }
    }
    strcpy(r->message,"Adding Time");
    r->elapsed_ms += 1000;
    r->air_active=0;
    h->audio();
    r->jump_fault=r->missed=0;
    h->reset();
    h->draw();
}

typedef struct { int step, sprite, offset, state, velocity; } Countdown;

void run_countdown(Race *r, Countdown *c, SequenceHost *h) {
    static const int sprites[]={21,21,21,22,23,24,25,26};
    static const int sounds[]={0,0,0,20,20,20,21,0};
    int phase=0;
    int32_t next=0;
    r->gear=r->y=r->clearance=0;
    c->velocity=c->offset=0;
    c->sprite=21;
    c->step=1;
    int32_t due=(int32_t)(h->now()+33);
    while (!r->expired) {
        r->seed=(int32_t)(4u*(uint32_t)r->seed + r->parity + h->now());
        h->keys();
        h->input();
        r->clock_ms=(int32_t)h->now();
        if (r->clock_ms > due) {
            h->read(r->frame-1,1);
            r->start_flag=1;
            r->active_sound=h->sound();
            due=(int32_t)(h->now()+33);
            if (!phase) {
                c->offset = r->y += 1536;
                c->state=1;
                if (c->offset > 84480) {
                    h->cue(30);
                    next=r->clock_ms+500;
                    phase=2;
                }
            } else {
                c->state=3;
                c->velocity+=256;
                c->offset-=c->velocity;
                h->keys();
                r->clearance=1;
                h->engine();
                if (phase < c->step) r->engine_enabled=1;
                if (r->clock_ms > next) {
                    c->step++;
                    next=r->clock_ms+500;
                    c->sprite=sprites[c->step];
                    if (sounds[c->step]) h->cue(sounds[c->step]);
                    if (c->step > 6) phase=10;
                }
                if ((r->keys & 2) && !r->gear && (c->step == 5 || c->step == 6)) {
                    r->gear=c->step == 6 ? 1 : -1;
                    h->cue(r->gear == 1 ? 2 : 23);
                }
            }
            h->draw();
        }
        h->keys();
        if (h->paused || phase > 8) break;
    }
    c->state=0;
}

int parse_stream_mode(const char *mode, int defaults, int *error) {
    char lead=mode[0];
    if (lead >= 'A' && lead <= 'Z') lead+='a'-'A';
    int flags;
    switch (lead) {
        case 'r': flags=1; break;
        case 'w': flags=2; break;
        case 'a': flags=0x82; break;
        default: *error=9; return 0;
    }
    char type=mode[1];
    if (type == '+') {
        flags|=3;
        type=mode[2];
    } else if ((type == 'b' || type == 't') && mode[2] == '+') flags|=3;
    if (type == 'b' || (type != 't' && defaults == 0x200)) flags|=0x40;
    return flags;
}
