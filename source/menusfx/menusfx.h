#ifndef STUNT_MENUSFX_H
#define STUNT_MENUSFX_H
#include <stdint.h>

enum {
    MENU_WIDTH = 640, MENU_HEIGHT = 480,
    FONT_SIDE = 8, FONT_COUNT = 256, FONT_AREA = FONT_SIDE * FONT_SIDE,
    PARTICLE_FRAMES = 24
};

typedef struct {
    uint8_t *glyph[FONT_COUNT];
    uint8_t pixels[FONT_COUNT][FONT_AREA];
} MenuFont;

MenuFont *create_menu_font(const uint8_t *pixels);
void load_menu_font(MenuFont **font, const uint8_t *pixels);
void draw_menu_glyph(const uint8_t *font, int x, int y, uint8_t glyph, uint8_t color,
                     uint8_t *dest, int pitch);
void draw_menu_text(const uint8_t *font, int x, int y, const uint8_t *text, uint8_t color,
                    uint8_t *dest);

typedef struct {
    int32_t x;
    int32_t y;
    uint8_t width;
    uint8_t height;
    int32_t action;
} CursorTarget;

typedef void (*CursorMove)(int x, int y);
void cursor_forward(int32_t *index, int32_t count, const CursorTarget *targets, CursorMove move);
void cursor_back(int32_t *index, const CursorTarget *targets, CursorMove move);

typedef struct {
    int32_t x;
    int32_t y;
    int32_t dx;
    int32_t dy;
    int32_t frame;
} MenuParticle;

typedef int (*RandomDraw)(void);
typedef void (*ParticleSprite)(int x, int y, uint32_t frame);
typedef void (*ParticleSound)(int id, int frequency);
int spawn_particle(MenuParticle **particles, int32_t *count, RandomDraw random_draw);
void move_particles(MenuParticle *particles, int32_t count);
void draw_particles(MenuParticle *particles, int32_t count, const uint32_t *frames,
                    RandomDraw random_draw, ParticleSprite draw, ParticleSound play);

typedef struct {
    uint32_t track;
    uint32_t playing;
    uint32_t started;
    uint32_t reduced;
} MenuAudio;

typedef void (*MenuStep)(void);
typedef void (*MenuTrack)(uint32_t);
void start_victory_audio(MenuAudio *audio, MenuTrack select, uint32_t (*ticks)(void));
void restore_menu_audio(MenuAudio *audio, MenuTrack configure, MenuStep update);
void release_menu_devices(MenuStep release_assets, MenuStep release_input);

typedef struct {
    uint32_t ready;
    uint32_t model;
    uint32_t object;
    uint32_t loaded_model;
    uint32_t loaded_object;
    int32_t x;
    int32_t y;
    int32_t z;
    int32_t rotation;
    int32_t phase;
    int32_t rate;
    int32_t angle;
    uint32_t camera;
} MenuPreview;

typedef enum {
    PREVIEW_LOAD, PREVIEW_POSITION, PREVIEW_ROTATE, PREVIEW_BIND,
    PREVIEW_CLEAR, PREVIEW_LIGHT, PREVIEW_TURN, PREVIEW_CAMERA,
    PREVIEW_BEGIN, PREVIEW_PASS, PREVIEW_DRAW
} PreviewEvent;

typedef void (*PreviewCall)(PreviewEvent event, uint32_t object, int32_t a, int32_t b, int32_t c);
void load_preview(MenuPreview *preview, uint32_t vehicle, PreviewCall call);
void draw_preview(MenuPreview *preview, PreviewCall call);
void copy_preview_colors(uint8_t *page, const uint8_t *model);
void bind_preview(MenuPreview *preview, uint8_t *page, const uint8_t *model,
                  MenuStep remap, PreviewCall call);
typedef struct {
    uintptr_t (*window)(void);
    void (*show)(uintptr_t owner, const char *text, const char *caption, unsigned flags);
    void (*terminate)(int status);
} MenuDialog;

void menu_message(const MenuDialog *dialog, const char *caption, const char *format, ...);
void menu_fatal(const MenuDialog *dialog, const char *caption, const char *format, ...);
#endif
