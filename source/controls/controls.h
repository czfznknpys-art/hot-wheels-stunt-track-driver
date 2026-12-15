#ifndef HW_CONTROLS_H
#define HW_CONTROLS_H
#include <stdint.h>

typedef struct {
    uint8_t width, height;
} ControlSize;

typedef struct {
    const ControlSize *sizes;
    int32_t x, y, width, height, initial, frame, kind, action;
} Control;

typedef struct {
    uint32_t transient, primary, secondary, dragging, allow_secondary;
    uint32_t pending, deadline, event, dragged;
} ControlState;

typedef struct {
    int32_t x, y, offset_x, offset_y;
} PiecePosition;

typedef struct {
    const PiecePosition *positions;
    int32_t first, variant;
} PieceChoice;

typedef struct {
    int32_t seconds, active, x, y;
} ControlTime;

typedef void (*ControlDraw)(int32_t x, int32_t y, uint32_t frame);
void reset_controls(Control *, int32_t);
int32_t hover_control(Control *, int32_t, float, float);
void finish_controls(ControlState *, Control *, int32_t, float, float,
                     uint32_t (*ticks)(void), void (*activate)(int32_t));
void clear_clicks(ControlState *);
void reset_results(Control *, ControlTime *, int32_t, uint32_t *);
void draw_results(Control *, const ControlTime *, int32_t, int32_t, int32_t,
                  const uint32_t *, ControlDraw);
int32_t mask_sample(const uint8_t *, int32_t, int32_t, int32_t, int32_t);
int32_t wheel_hit(const uint8_t *, float, float);
void scroll_editor(int32_t *, int32_t *, int32_t, int32_t);
void set_variants(PieceChoice *, int32_t, int32_t);
int32_t piece_hit(const PieceChoice *, int32_t, const ControlSize *, float, float);
void draw_pieces(const PieceChoice *, int32_t, const ControlSize *, const uint32_t *, ControlDraw);
#endif
