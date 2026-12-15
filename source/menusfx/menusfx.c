#include "menusfx.h"
#include <stdlib.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

enum {
    VICTORY_TRACK = 10, PARTICLE_SOUND = 2, PARTICLE_PERIOD = 12,
    COLOR_FIRST = 48, COLOR_END = 79, RGB_COMPONENTS = 3, ROTATION_OFFSET = 80
};

void start_victory_audio(MenuAudio *audio, MenuTrack select, uint32_t (*ticks)(void)) {
    select(VICTORY_TRACK);
    audio->started = ticks();
}

void restore_menu_audio(MenuAudio *audio, MenuTrack configure, MenuStep update) {
    audio->playing = audio->track;
    configure(audio->playing);
    audio->started = 0;
    if (!audio->reduced) update();
}

static void position_preview(const MenuPreview *preview, PreviewCall call) {
    call(PREVIEW_POSITION, preview->object, preview->x, preview->y, preview->z);
}

void draw_preview(MenuPreview *preview, PreviewCall call) {
    call(PREVIEW_CLEAR, UINT32_MAX, 0, 0, 0);
    call(PREVIEW_LIGHT, preview->object, 0, -256, 0);
    position_preview(preview, call);
    if (preview->rotation) {
        /* Truncate phase + 60/rate * 40 as a single expression. Masked
           x87 division by zero or an overflowing FISTP yields INT32_MIN. */
        int64_t total = (int64_t)preview->phase * preview->rate + 2400;
        int64_t next = preview->rate ? total / preview->rate : INT32_MIN;
        preview->phase = next < INT32_MIN || next > INT32_MAX ? INT32_MIN : (int32_t)next;
        call(PREVIEW_TURN, preview->object, preview->rotation - ROTATION_OFFSET,
             preview->phase, preview->angle);
        if (preview->phase > 5000) preview->phase &= 4095;
    }
    call(PREVIEW_CAMERA, preview->object, preview->camera, 0, 0);
    call(PREVIEW_BEGIN, 0, 0, 0, 0);
    call(PREVIEW_PASS, 0, 0, 0, 0);
    call(PREVIEW_DRAW, 0, 0, 0, 0);
}

int spawn_particle(MenuParticle **particles, int32_t *count, RandomDraw random_draw) {
    if (*count < 0 || *count == INT32_MAX || (size_t)*count >= SIZE_MAX / sizeof(MenuParticle))
        return 0;
    int side = random_draw() % 10;
    MenuParticle *array = realloc(*particles, (*count + 1) * sizeof(*array));
    if (!array) return 0;
    *particles = array;
    MenuParticle *p = &array[*count];
    ++*count;
    p->x = side < 5 ? 185 : 125;
    p->y = 280;
    p->dx = random_draw() % 10 - 5;
    p->dy = random_draw() % 5 - 10;
    p->frame = 0;
    return 1;
}

void move_particles(MenuParticle *particles, int32_t count) {
    for (int32_t i = 0; i < count; ++i) {
        MenuParticle *p = particles + i;
        int phase = p->frame % PARTICLE_PERIOD;
        if (phase < 6) {
            p->x += p->dx;
            p->y += p->dy;
        } else if (phase < 9) {
            p->x += p->dx / 2;
            p->y += p->dy / 2;
        }
    }
}

void draw_particles(MenuParticle *particles, int32_t count, const uint32_t *frames,
                    RandomDraw random_draw, ParticleSprite draw, ParticleSound play) {
    for (int32_t i = 0; i < count; ++i) {
        MenuParticle *p = particles + i;
        draw(p->x, p->y, frames[p->frame]);
        if (++p->frame >= PARTICLE_FRAMES) {
            if (random_draw() % 2) play(PARTICLE_SOUND, random_draw() % 4000 + 9000);
            p->frame = 0;
        }
    }
}

void release_menu_devices(MenuStep release_assets, MenuStep release_input) {
    release_assets();
    release_input();
}

static void show_message(const MenuDialog *dialog, const char *caption,
                         const char *format, va_list args) {
    char text[512];
    vsnprintf(text, sizeof(text), format, args);
    dialog->show(dialog->window(), text, caption, 0);
}

void menu_message(const MenuDialog *dialog, const char *caption, const char *format, ...) {
    va_list args;
    va_start(args, format);
    show_message(dialog, caption, format, args);
    va_end(args);
}

void menu_fatal(const MenuDialog *dialog, const char *caption, const char *format, ...) {
    va_list args;
    va_start(args, format);
    show_message(dialog, caption, format, args);
    va_end(args);
    /* Retail passes zero to the termination routine even on this path. */
    dialog->terminate(0);
}

static void center_cursor(const CursorTarget *target, CursorMove move) {
    move(target->x + target->width / 2, target->y + target->height / 2);
}

void cursor_forward(int32_t *index, int32_t count, const CursorTarget *targets, CursorMove move) {
    /* The original checks the action before wrapping, and permits index == count. */
    if (!targets[*index].action) {
        if (*index > count) *index = 0;
        else center_cursor(&targets[*index], move);
    }
    ++*index;
}

void cursor_back(int32_t *index, const CursorTarget *targets, CursorMove move) {
    if (*index > 0) --*index;
    else *index = 0;
    center_cursor(&targets[*index], move);
}

void bind_preview(MenuPreview *preview, uint8_t *page, const uint8_t *model,
                  MenuStep remap, PreviewCall call) {
    if (!preview->ready) {
        preview->ready = 1;
        copy_preview_colors(page, model);
        remap();
    }
    call(PREVIEW_BIND, 0, MENU_WIDTH, MENU_HEIGHT, 0);
}

void copy_preview_colors(uint8_t *page, const uint8_t *model) {
    for (int i = COLOR_FIRST * RGB_COMPONENTS; i < COLOR_END * RGB_COMPONENTS; ++i)
        page[i] = (uint8_t)(model[i] << 2);
}

void load_preview(MenuPreview *preview, uint32_t vehicle, PreviewCall call) {
    call(PREVIEW_LOAD, vehicle, 0, 0, 0);
    preview->model = preview->loaded_model;
    preview->object = preview->loaded_object;
    preview->ready = 0;
    position_preview(preview, call);
    call(PREVIEW_ROTATE, preview->object, preview->rotation - ROTATION_OFFSET, preview->phase, 0);
}

void load_menu_font(MenuFont **font, const uint8_t *pixels) {
    *font = create_menu_font(pixels);
}

MenuFont *create_menu_font(const uint8_t *pixels) {
    MenuFont *font = malloc(sizeof(*font));
    if (!font) return NULL;
    for (int i = 0; i < FONT_COUNT; ++i) font->glyph[i] = font->pixels[i];
    memcpy(font->pixels, pixels, sizeof(font->pixels));
    return font;
}

void draw_menu_text(const uint8_t *font, int x, int y, const uint8_t *text, uint8_t color,
                    uint8_t *dest) {
    while (x < MENU_WIDTH && *text) {
        draw_menu_glyph(font, x, y, *text++, color, dest, MENU_WIDTH);
        x += FONT_SIDE;
    }
}

void draw_menu_glyph(const uint8_t *font, int x, int y, uint8_t glyph, uint8_t color,
                     uint8_t *dest, int pitch) {
    if (x <= -FONT_SIDE || x >= MENU_WIDTH || y <= -FONT_SIDE || y >= MENU_HEIGHT) return;
    const uint8_t *src = font + glyph * FONT_AREA;
    for (int row = 0; row < FONT_SIDE; ++row) {
        for (int col = 0; col < FONT_SIDE; ++col) {
            int px = x + col;
            int py = y + row;
            if (*src++ && px >= 0 && px < MENU_WIDTH && py >= 0 && py < MENU_HEIGHT)
                dest[(ptrdiff_t)py * pitch + px] = color;
        }
    }
}
