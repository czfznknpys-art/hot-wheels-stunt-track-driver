#ifndef STUNT_RESULTS_H
#define STUNT_RESULTS_H
#include <stdint.h>

/* Sprite arguments are opaque handles. DRAW uses the original mask 15. */
enum ResultEvent { DRAW, CLOCK_MS, PRESENT, PLAY, PLAYING, SERVICE,
                   TRICK_PHASE, CRASH_PHASE, CLEAR_640_480, SPAWN, UPDATE, LABELS, BACKDROP, RANDOM_DRAW, GROW_LIST, PIECE_LOAD, EDITOR_BACKGROUND, PICK, PLACE, RECT_COPY, MODEL_LOAD, MODEL_POSITION, MODEL_ANGLES, MODEL_PALETTE, MODEL_SURFACE, MODEL_CLEAR, MODEL_LIGHT, MODEL_TURN, MODEL_SUBMIT };
typedef uint32_t (*ResultService)(enum ResultEvent, int x, int y, uint32_t arg);

typedef struct {
    uint32_t deadline, flags;
} ResultClock;

typedef struct {
    int records[3], width, height, x, y, small_width;
    int seconds, show, mode, first, played, awards, score;
    int award_x, award_y, trick_x, trick_y, crash_x, crash_y;
    int frame, frames;
    ResultClock automatic, counted, fireworks;
    uint32_t page_start;
    int active, sound, enabled, expired, particles, pressed, armed, buttons[3];
    ResultClock reveal;
    int score_x, score_y, partial_x, partial_y, crashes, backdrop;
    uint32_t next_spawn, sample, spawn_flags;
    int burst_size, fps;
    const uint32_t *large, *small, *award, *trick, *crash, *partial;
    ResultService call;
} Results;

typedef struct { int x, y, visible, frame, unused; } ResultWheel;
typedef struct { int x, y, frame; const uint32_t *sprites; } ResultControl;
typedef struct {
    float x, y;
    int color, kind;
    uint32_t life, period, next, end;
    float vx, vy;
} ResultParticle;
void result_sprite(Results *, int, int, int, const uint32_t *);
void result_minutes(Results *, int, int, int, int);
void result_seconds(Results *, int, int, int, int);
void result_count(Results *, int, int, int);
void small_minutes(Results *, int, int, int);
void small_seconds(Results *, int, int, int);
void result_records(Results *);
void result_page(Results *);
void result_awards(Results *);
void trick_row(Results *);
void trick_count(Results *, int);
void trick_icon(Results *, int, int);
void crash_icons(Results *, int);
void result_fireworks(Results *);
void particle_plot(Results *, int, int, int, uint8_t, uint8_t *, ResultParticle *);
void result_panels(Results *, const uint32_t *);
void result_wheels(Results *, const ResultWheel *, int, const uint32_t *);
void result_controls(Results *, const ResultControl *, int);

enum PictureOp { LOAD_PCX, COPY_PCX, FREE_PCX, LOAD_ERROR };
typedef uint32_t (*PictureService)(enum PictureOp, const char *file, uint32_t image);
uint32_t result_backdrop(PictureService, int, int, int, int);
typedef struct { int low, cropped, width, height; } ResultDisplay;
void cycle_display(ResultDisplay *);
int result_approach(int, int, int);
void clear_page(uint8_t *);

typedef struct { int x, y, base, offset; } Piece;
typedef struct { int x, y, width, height; uint32_t image; } Badge;
void selection_badges(Results *, const Badge *, int, int, const uint32_t *);
void vehicle_meters(Results *, int, int, int, const uint32_t *);
void piece_load(Results *, uint32_t *, int *);
void piece_draw(Results *, const Piece *, int, int, const uint32_t *);
void piece_rect(uint8_t *, int, int, int, int, int);
void trick_phase(Results *);
void crash_phase(Results *);
void rocket_spawn(Results *, ResultParticle *);
void rocket_burst(Results *, ResultParticle *, int);
void rocket_update(Results *, ResultParticle *, uint8_t *);

typedef struct {
    const Piece *pieces;
    const uint32_t *sprites, *panels;
    const ResultControl *controls;
    int count, reverse, pressed, placed, control_count;
} PieceEditor;
void piece_editor(Results *, PieceEditor *);

typedef struct {
    int active, blocked, click, selected, model, pitch, angle, fps;
    float x, y;
} PreviewState;
void vehicle_preview(Results *, PreviewState *, const uint8_t *, const ResultWheel *);
#endif
