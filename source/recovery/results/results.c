#include "results.h"
#include <string.h>

void result_sprite(Results *s, int x, int y, int frame, const uint32_t *sprites)
{
    s->call(DRAW, x, y, sprites[frame]);
}

void result_minutes(Results *s, int x, int y, int minutes, int base)
{
    result_sprite(s, x, y, base + minutes, s->large);
    result_sprite(s, x + s->width + 1, y + 1, base + 10, s->large);
}

void result_seconds(Results *s, int x, int y, int seconds, int base)
{
    result_sprite(s, x, y, base + seconds / 10, s->large);
    result_sprite(s, x + s->width, y, base + seconds % 10, s->large);
}

void result_count(Results *s, int x, int y, int value)
{
    if (value > 99)
        result_sprite(s, x - 12, y, value / 100, s->large);
    result_sprite(s, x, y, value % 100 / 10, s->large);
    result_sprite(s, x + 12, y, value % 10, s->large);
}

void small_minutes(Results *s, int x, int y, int minutes)
{
    result_sprite(s, x, y, minutes, s->small);
    result_sprite(s, x + 10, y, 10, s->small);
}

void small_seconds(Results *s, int x, int y, int seconds)
{
    result_sprite(s, x, y, seconds / 10, s->small);
    result_sprite(s, x + s->small_width, y, seconds % 10, s->small);
}

void result_records(Results *s)
{
    static const int left[] = {212, 312, 417};
    for (int i = 0; i < 3; ++i) {
        int base = (i + 1) * 11;
        result_minutes(s, left[i], 405, s->records[i] / 60, base);
        result_seconds(s, left[i] + 20, 405, s->records[i] % 60, base);
    }
}

static uint32_t tick(Results *s)
{
    return s->call(CLOCK_MS, 0, 0, 0);
}

void result_awards(Results *s)
{
    for (int i = 0; i < s->awards && i < 5; ++i) {
        uint32_t end = tick(s) + 350;
        result_sprite(s, s->award_x + i * 65, s->award_y, 0, s->award);
        if (!s->mode) {
            s->call(PRESENT, 0, 0, 0);
            s->call(PLAY, 0, 0, 4);
            while (tick(s) < end)
                s->call(SERVICE, 0, 0, 0);
        }
    }
}

void trick_icon(Results *s, int column, int frame)
{
    result_sprite(s, s->trick_x + 75 * column, s->trick_y, frame, s->trick);
}

static void start_clock(Results *s, ResultClock *c, unsigned delay)
{
    if (!(c->flags & 1)) {
        c->flags |= 1;
        c->deadline = tick(s) + delay;
    }
}

/* Two independently initialized clocks advance the same animation frame. */
static void animate(Results *s, ResultClock *clock, int count)
{
    start_clock(s, clock, 50);
    if (tick(s) > clock->deadline) {
        clock->deadline = tick(s) + 50;
        if (++s->frame >= s->frames)
            s->frame = 0;
    }
    for (int i = 0; i < count; ++i)
        trick_icon(s, i, s->frame);
}

void trick_row(Results *s)
{
    int count = s->score / 10;
    animate(s, &s->automatic, count > 5 ? 5 : count);
}

void trick_count(Results *s, int count)
{
    animate(s, &s->counted, count);
}

void crash_icons(Results *s, int count)
{
    for (int i = 0; i < count; ++i) {
        int row = i / 5;
        result_sprite(s, s->crash_x + (i % 5) * 65 + (row ? 3 : 0),
                      s->crash_y + row * 5, row % 2, s->crash);
    }
}

/* Valid particle index required. An off-screen particle is removed immediately. */
void particle_plot(Results *s, int index, int x, int y, uint8_t color,
                   uint8_t *screen, ResultParticle *list)
{
    if (!screen)
        return;
    if ((unsigned)x < 640 && (unsigned)y < 480) {
        screen[y * 640 + x] = color;
        return;
    }
    --s->particles;
    memmove(list + index, list + index + 1, (s->particles - index) * sizeof *list);
}

void result_fireworks(Results *s)
{
    start_clock(s, &s->fireworks, 25);
    s->active = 1;
    if ((s->pressed && s->armed) || s->buttons[0] || s->buttons[1] || s->buttons[2]) {
        s->active = s->particles = s->enabled = s->pressed = 0;
        s->expired = 1;
        s->page_start = 0;
        return;
    }
    if (s->sound) {
        s->call(PLAY, 0, 0, 3);
        s->sound = 0;
    }
    if (tick(s) > s->page_start + 15000u)
        s->expired = 1;
    if (s->expired && !s->particles)
        s->active = 0;
    else
        s->call(CLEAR_640_480, 0, 0, 0);
    if (s->enabled && !s->expired)
        s->call(SPAWN, 0, 0, 0);
    if (s->enabled)
        s->call(UPDATE, 0, 0, 0);
}

void result_page(Results *s)
{
    result_records(s);
    if (s->seconds > 599)
        s->seconds = 599;
    if (s->seconds <= 0 || s->mode < 0)
        return;
    if (s->show) {
        int x = s->x + s->width / 2, y = s->y + s->height / 2;
        result_minutes(s, x, y, s->seconds / 60, 0);
        result_seconds(s, x + 18, y, s->seconds % 60, 0);
    }
    switch (s->mode) {
    case 0:
        if (s->first && !s->played) {
            uint32_t handle = s->call(PLAY, 0, 0, 22);
            while (s->call(PLAYING, 0, 0, handle))
                s->call(SERVICE, 0, 0, 0);
            s->first = 0;
            s->played = 1;
        }
        result_awards(s);
        break;
    case 1:
        s->call(TRICK_PHASE, 0, 0, 0);
        break;
    case 2:
        s->call(CRASH_PHASE, 0, 0, 0);
        s->page_start = tick(s);
        break;
    default:
        if (s->active)
            result_fireworks(s);
        else {
            result_awards(s);
            s->call(TRICK_PHASE, 0, 0, 0);
            s->call(CRASH_PHASE, 0, 0, 0);
        }
    }
}

void result_panels(Results *s, const uint32_t *sprites)
{
    static const int x[] = {106, 318, 532};
    if (sprites)
        for (int i = 0; i < 3; ++i)
            result_sprite(s, x[i], 240, i, sprites);
}

void result_wheels(Results *s, const ResultWheel *wheels, int count, const uint32_t *sprites)
{
    for (int i = 0; i < count; ++i)
        if (wheels[i].visible)
            result_sprite(s, wheels[i].x, wheels[i].y, wheels[i].frame, sprites);
}

void result_controls(Results *s, const ResultControl *controls, int count)
{
    for (int i = 0; i < count; ++i)
        result_sprite(s, controls[i].x, controls[i].y, controls[i].frame, controls[i].sprites);
}

static uint32_t backdrop_layer(PictureService picture, const char *file)
{
    uint32_t image = picture(LOAD_PCX, file, 0);
    picture(image ? COPY_PCX : LOAD_ERROR, file, image);
    return image;
}

/* The original explicitly releases the first PCX only on the trophy path. */
uint32_t result_backdrop(PictureService picture, int gold, int silver, int bronze, int stage)
{
    uint32_t image = backdrop_layer(picture, "congratf.pcx");
    if (gold)
        return backdrop_layer(picture, "congratg.pcx");
    if (silver)
        return backdrop_layer(picture, "congrats.pcx");
    if (bronze)
        return backdrop_layer(picture, "congratb.pcx");
    if (stage > 5) {
        if (image)
            picture(FREE_PCX, "congratf.pcx", image);
        return backdrop_layer(picture, "congratt.pcx");
    }
    return image;
}

void cycle_display(ResultDisplay *d)
{
    if (d->cropped)
        *d = (ResultDisplay){0, 0, 640, 480};
    else if (d->low)
        *d = (ResultDisplay){1, 1, 320, 200};
    else
        *d = (ResultDisplay){1, 0, 320, 240};
}

/* Input domain: game coordinates and nonnegative steps. */
int result_approach(int current, int target, int limit)
{
    int distance = current < target ? target - current : current - target;
    int step = distance < limit ? distance : limit;
    return current < target ? current + step : current - step;
}

void clear_page(uint8_t *page)
{
    if (page)
        memset(page, 0, 640 * 480);
}

void vehicle_meters(Results *s, int a, int b, int c, const uint32_t *bank)
{
    int frames[] = {(int)(a * 0.0234375L - 1), (int)(b * (long double)0.096f - 1),
                    (int)(c * (long double)0.04f - 1)};
    const int y[] = {374,415,455};
    for (int i = 0; i < 3; ++i)
        result_sprite(s, 230, y[i], frames[i] < 0 ? 0 : frames[i], bank);
}

void selection_badges(Results *s, const Badge *objects, int count, int selected,
                      const uint32_t *bank)
{
    for (int i = 0; i < count; ++i) {
        const Badge *o = &objects[i];
        if (o->image) {
            result_sprite(s, o->x + o->width / 2, o->y + o->height / 2, i == selected, bank);
            s->call(RECT_COPY, o->x, o->y, o->image);
        }
    }
}

void piece_load(Results *s, uint32_t *bank, int *count)
{
    if (!*bank) {
        *count = 16;
        *bank = s->call(PIECE_LOAD, 0, 0, 0);
    }
}

void piece_draw(Results *s, const Piece *pieces, int count, int reverse,
                const uint32_t *bank)
{
    /* 421bc6 writes the outer index, not the inner candidate. For valid
       layouts with a positive y this produces simple reverse placement order. */
    for (int n = 0; n < count; ++n) {
        const Piece *p = &pieces[reverse ? count - 1 - n : n];
        result_sprite(s, p->x, p->y, p->base + p->offset, bank);
    }
}

void piece_rect(uint8_t *page, int left, int top, int right, int bottom, int fill)
{
    /* The original filled path tests y against 640 and top against 480.
       The caller is responsible for supplying valid drawing coordinates. */
    if (fill) {
        for (int y = top; y < bottom; ++y)
            if ((unsigned)y < 640 && (unsigned)top < 480)
                for (int x = left; x < right; ++x)
                    page[640*y + x] = 255;
    } else {
        for (int x = left; x < right; ++x)
            page[640*top + x] = page[640*bottom + x] = 255;
        for (int y = top; y < bottom; ++y)
            page[640*y + left] = page[640*y + right] = 255;
    }
}

static void elapsed(Results *s)
{
    if (s->show) {
        int x = s->x + s->width / 2, y = s->y + s->height / 2;
        result_minutes(s, x, y, s->seconds / 60, 0);
        result_seconds(s, x+18, y, s->seconds % 60, 0);
    }
}

static void score_value(Results *s)
{
    if (s->score < 1000)
        result_count(s, s->score_x, s->score_y, s->score);
}

void trick_phase(Results *s)
{
    start_clock(s, &s->reveal, 50);
    if (s->score < 0)
        s->score = 0;
    score_value(s);
    int full = s->score / 10, rest = s->score % 10;
    if (full >= 5) {
        full = 5;
        rest = 0;
    }
    trick_row(s);
    for (int i = 0; i < full + rest; ++i) {
        int whole = i < full;
        if (!whole && s->mode != 1) {
            result_sprite(s, s->partial_x + full*75, s->partial_y, rest-1, s->partial);
            break;
        }
        uint32_t end = tick(s) + (whole ? 250 : 100);
        if (s->mode != 1)
            continue;
        if (s->backdrop)
            s->call(BACKDROP, 0, 0, s->backdrop);
        if (whole) {
            trick_icon(s, i, 0);
            s->call(PLAY, 0, 0, 2);
            s->call(LABELS, 0, 0, 0);
            result_records(s);
            trick_count(s, i);
            score_value(s);
        } else {
            result_sprite(s, s->partial_x + full*75, s->partial_y, i-full, s->partial);
            s->call(PLAY, 2, 0, 4);
            trick_row(s);
            result_records(s);
            score_value(s);
            s->call(LABELS, 0, 0, 0);
        }
        result_awards(s);
        elapsed(s);
        s->call(PRESENT, 0, 0, 0);
        while (tick(s) < end)
            s->call(SERVICE, 0, 0, 0);
    }
}

void crash_phase(Results *s)
{
    for (int i = 0; i < s->crashes; ++i) {
        tick(s);
        if (s->mode != 2) {
            int row = i / 5;
            result_sprite(s, s->crash_x + (i % 5)*65 + (row ? 3 : 0),
                          s->crash_y + row*5, row%2, s->crash);
            continue;
        }
        uint32_t handle = s->call(PLAY, i < 5 ? i : 0, 0, 18);
        while (s->call(PLAYING, 0, 0, handle)) {
            if (s->backdrop)
                s->call(BACKDROP, 0, 0, s->backdrop);
            s->call(LABELS, 0, 0, 0);
            result_awards(s);
            s->call(TRICK_PHASE, 0, 0, 0);
            result_records(s);
            crash_icons(s, i+1);
            score_value(s);
            elapsed(s);
            s->call(PRESENT, 0, 0, 0);
            s->call(SERVICE, 0, 0, 0);
        }
    }
}

static int random_draw(Results *s)
{
    return (int)s->call(RANDOM_DRAW, 0, 0, 0);
}

static float velocity(Results *s, float scale, float bias)
{
    return (float)(random_draw(s) * (long double)scale / 32768 + bias);
}

static void lifetime(Results *s, ResultParticle *p, int rocket)
{
    p->period = rocket ? 3 + random_draw(s)%2 : 10 + random_draw(s)%10;
    p->life = rocket ? 1150 + random_draw(s)%250 : 1500 + random_draw(s)%1000;
    p->next = tick(s) + p->period;
    p->end = tick(s) + p->life;
}

void rocket_spawn(Results *s, ResultParticle *list)
{
    if (!(s->spawn_flags & 1)) {
        s->spawn_flags |= 1;
        s->next_spawn = tick(s) + 150;
    }
    s->sample = tick(s);
    if ((int32_t)s->sample < (int32_t)s->next_spawn)
        return;
    s->next_spawn = tick(s) + 150;
    ResultParticle *p = list + s->particles++;
    s->call(GROW_LIST, 0, 0, s->particles * 40u);
    p->x = 200 + random_draw(s)%240;
    p->y = 479;
    p->color = 15;
    p->kind = 1;
    p->vx = velocity(s, 4, -2);
    p->vy = velocity(s, 3.5f, 3);
    lifetime(s, p, 1);
    s->sample = 0;
}

void rocket_burst(Results *s, ResultParticle *list, int index)
{
    int first = s->particles;
    s->particles += s->burst_size + random_draw(s)%20;
    s->call(GROW_LIST, 0, 0, s->particles * 40u);
    int color = random_draw(s)%16;
    for (int i = first; i < s->particles; ++i) {
        ResultParticle *p = list + i;
        tick(s);
        p->x = list[index].x;
        p->y = list[index].y;
        p->color = color;
        p->kind = 4;
        p->vx = velocity(s, 6.23492336f, -3.1f);
        p->vy = velocity(s, 6.78624249f, -3.1f);
        lifetime(s, p, 0);
    }
}

void rocket_update(Results *s, ResultParticle *list, uint8_t *screen)
{
    for (int i = 0; i < s->particles; ++i) {
        ResultParticle *p = list + i;
        int kind = p->kind;
        if (kind == 3) {
            --s->particles;
            memmove(p, p+1, (s->particles-i)*sizeof *p);
            continue;
        }
        if (kind != 1 && kind != 2 && kind != 4)
            continue;
        if (kind == 1 || tick(s) >= p->next) {
            long double step = 60.0L / s->fps;
            long double vx = p->vx + step*0.002;
            long double vy = p->vy - step*(kind == 2 ? 0.08 : 0.025);
            p->vx = (float)vx;
            p->vy = (float)vy;
            p->x = (float)(p->x + step*vx);
            p->y = (float)(p->y - step*vy);
            p->next = tick(s) + p->period;
        }
        if (kind == 2) {
            p->kind = 3;
            rocket_burst(s, list, i);
            continue;
        }
        if (kind == 4 && tick(s) >= p->end)
            p->kind = 3;
        particle_plot(s, i, (int)p->x, (int)p->y, (uint8_t)p->color, screen, list);
        if (kind == 1 && tick(s) >= p->end) {
            p->kind = 2;
            s->call(PLAY, 0, 9000 + random_draw(s)%4000, 2);
        }
    }
}

void piece_editor(Results *s, PieceEditor *editor)
{
    s->call(EDITOR_BACKGROUND, 0, 0, 0);
    int hit = (int32_t)s->call(PICK, 0, 0, 0);
    piece_draw(s, editor->pieces, editor->count, editor->reverse, editor->sprites);
    if (hit >= 0 && editor->pressed) {
        s->call(PLAY, 0, 0, 4);
        s->call(PLACE, 0, 0, hit);
        editor->placed = 1;
    }
    result_panels(s, editor->panels);
    result_controls(s, editor->controls, editor->control_count);
}

/* Model, palette and rendering services own the native 3D object handles.
   The fifth wheel word identifies the model passed to the loader. */
void vehicle_preview(Results *s, PreviewState *p, const uint8_t *mask,
                     const ResultWheel *wheels)
{
    if (!p->active)
        return;
    int index = !p->blocked && mask ? mask[(int)p->x + 640*(int)p->y] - 1 : -1;
    if ((unsigned)index < 12 && p->click && wheels[index].visible) {
        s->call(PLAY, index%6, 0, index < 6 ? 6 : 7);
        p->selected = index;
        int model = wheels[index].unused;
        s->call(MODEL_LOAD, 0, 0, model);
        s->call(MODEL_POSITION, 0, 0, 0);
        s->call(MODEL_ANGLES, p->pitch-80, p->angle, 0);
        p->model = model;
        s->call(MODEL_PALETTE, 0, 0, 0);
        s->call(MODEL_SURFACE, 640, 480, 0);
    }
    s->call(MODEL_CLEAR, 0, 0, UINT32_MAX);
    s->call(MODEL_LIGHT, -256, -256, 1);
    s->call(MODEL_POSITION, 0, 0, 0);
    if (p->pitch) {
        p->angle = (int)(p->angle + 60.0L/p->fps * 40);
        s->call(MODEL_TURN, p->pitch-80, p->angle, 0);
        if (p->angle > 5000)
            p->angle &= 4095;
    }
    s->call(MODEL_SUBMIT, 0, 0, 0);
}
