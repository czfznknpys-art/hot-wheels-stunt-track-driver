#include "prompts.h"
#include "app.h"
#include "../../garage/decode.h"
#include <inttypes.h>
#include "../../assets/assets.h"
#include "../../tracks/compile.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int16_t x, y, width, height;
} PieceFrame;

/* GAR1 is written by garage_data.py, without any PC pointers. */
typedef struct {
    int32_t start_x, start_y;
    Piece items[16];
    PieceFrame frame[64];
} GarageData;

enum { GARAGE_SIZE = 12 + 16 * 220 + 64 * 8 };
static GarageData data;
static uint8_t mask[640 * 480];
static int slot = -1;
static int selected;
static int last_selected;
static const char *last_notice;
static const char *notice;

/* Negative means an I/O error, zero means missing, positive means bytes read. */
static int read_file(const char *path, void *dest, size_t capacity) {
    FILE *file = fopen(path, "rb");
    if (!file) return errno == ENOENT ? 0 : -1;
    size_t length = fread(dest, 1, capacity, file);
    int valid = length && fgetc(file) == EOF && !ferror(file);
    if (fclose(file) != 0) return -1;
    return valid ? (int)length : -1;
}

static int load_assets(void) {
    char path[512];
    snprintf(path, sizeof path, "%s/MENUDATA/GARAGE.BIN", root_path);
    uint8_t encoded[GARAGE_SIZE];
    if (read_file(path, encoded, sizeof encoded) != GARAGE_SIZE ||
        memcmp(encoded, "GAR1", 4)) return 0;
    data.start_x = stunt_read_i32(encoded + 4);
    data.start_y = stunt_read_i32(encoded + 8);
    if ((uint32_t)data.start_x >= 640 || (uint32_t)data.start_y >= 480) return 0;
    for (int i = 0; i < 64; ++i) {
        const uint8_t *f = encoded + 12 + 16 * 220 + 8 * i;
        data.frame[i] = (PieceFrame){stunt_read_i16(f), stunt_read_i16(f + 2),
                                    stunt_read_i16(f + 4), stunt_read_i16(f + 6)};
    }
    for (int i = 0; i < 16; ++i) {
        Piece *p = &data.items[i];
        const uint8_t *def = encoded + 12 + 220 * i;
        if (!garage_decode_piece(p, def, def + 44) ||
            !memchr(p->name, 0, sizeof p->name) || p->sprite != 4 * i ||
            !(p->seconds > 0 && p->seconds < 10)) return 0;
        for (int j = 0; j < 4; ++j) {
            const Connection *c = &p->shapes[j];
            if ((unsigned)c->x >= 640 || (unsigned)c->y >= 480 ||
                (unsigned)c->in_x >= 256 || (unsigned)c->in_y >= 256 ||
                (unsigned)c->out_x >= 256 || (unsigned)c->out_y >= 256) return 0;
        }
    }
    uint8_t compressed[16384];
    snprintf(path, sizeof path, "%s/MENUDATA/GARAGE.MAP", root_path);
    int length = read_file(path, compressed, sizeof compressed);
    ImageSize size;
    return length > 0 && asset_pcx((Asset){compressed, (size_t)length},
                                 mask, sizeof mask, &size) &&
           size.width == 640 && size.height == 480;
}

static void track_path(char path[512], int index, const char *extension) {
    snprintf(path, 512, "%s/SAVES/TRACK%d.%s", root_path, index, extension);
}

int editor_open(App *a) {
    slot = -1;
    if (!root_path || !*root_path || strlen(root_path) > 470 ||
        (unsigned)a->slot >= 4 || !load_assets()) return 0;
    Garage *g = &a->garage;
    *g = (Garage){0};
    memcpy(g->items, data.items, sizeof g->items);
    g->start_x = data.start_x;
    g->start_y = data.start_y;
    g->mask = mask;
    g->mask_length = sizeof mask;

    char path[512], text[1024];
    track_path(path, a->slot, "VIT");
    int length = read_file(path, text, sizeof text);
    if (!length) {
        track_path(path, a->slot, "BAK");
        length = read_file(path, text, sizeof text);
    }
    if (!length) {
        track_path(path, a->slot, "DAT");
        length = read_file(path, text, sizeof text);
    }
    if (length <= 0 || !garage_load(g, text, (size_t)length)) return 0;
    g->dirty = 0;
    slot = a->slot;
    selected = 1;
    notice = NULL;
    return 1;
}

static int save_course(App *a) {
    Garage *g = &a->garage;
    char path[512], temp[512], backup[512], text[1024];
    track_path(path, slot, "VIT");
    track_path(temp, slot, "TMP");
    track_path(backup, slot, "BAK");
    size_t length = garage_save(g, text, sizeof text);
    Times updated = a->times;
    if (!length || !compile_garage(g, (unsigned)slot, &updated, a->pieces,
                                   sizeof a->pieces, NULL, NULL)) return 0;
    FILE *file = fopen(temp, "wb");
    if (!file) return 0;
    int complete = fwrite(text, 1, length, file) == length;
    if (fclose(file) != 0 || !complete) {
        remove(temp);
        return 0;
    }
    /* Vita rename may require an unused destination. Keep the previous slot
       until both the course and its associated times have been committed. */
    FILE *old = fopen(path, "rb");
    if (old) {
        fclose(old);
        if (remove(backup) && errno != ENOENT) return 0;
        if (rename(path, backup)) return 0;
    } else if (errno != ENOENT) return 0;
    if (rename(temp, path)) {
        rename(backup, path);
        return 0;
    }
    Times before = a->times;
    a->times = updated;
    if (!profile_save(a)) {
        a->times = before;
        remove(path);
        rename(backup, path);
        return 0;
    }
    remove(backup);
    g->dirty = 0;
    return 1;
}

int editor_input(App *a, unsigned pressed) {
    if (slot < 0 || slot != a->slot || (pressed & UI_BACK)) return -1;
    Garage *g = &a->garage;
    if (pressed) notice = NULL;
    if (pressed & UI_START) {
        if (!g->count) notice = "ADD A PIECE FIRST";
        else if (save_course(a)) return 1;
        else notice = "SAVE FAILED";
    } else if (pressed & UI_SQUARE) {
        garage_undo(g);
    } else if (pressed & UI_OK) {
        if (g->count >= 256) notice = "TRACK FULL";
        else if (garage_add(g, (unsigned)selected)) g->dirty = 1;
        else notice = "OUTSIDE FLOOR";
    } else if (pressed & UI_LEFT) selected = (selected + 15) % 16;
    else if (pressed & UI_RIGHT) selected = (selected + 1) % 16;
    else if (pressed & UI_UP) selected = (selected + 12) % 16;
    else if (pressed & UI_DOWN) selected = (selected + 4) % 16;
    return 0;
}

static void fill(int x, int y, int width, int height, uint32_t color) {
    for (int j = y; j < y + height; ++j)
        if ((unsigned)j < 480)
            for (int i = x; i < x + width; ++i)
                if ((unsigned)i < 640) canvas[640*j + i] = color;
}

static void draw_piece(int frame, int x, int y, int highlight) {
    const PieceFrame *f = &data.frame[frame];
    int left = x + f->x, top = y + f->y;
    if (highlight) {
        uint32_t yellow = 0xff26dcff;
        fill(left - 3, top - 3, f->width + 6, 2, yellow);
        fill(left - 3, top + f->height + 1, f->width + 6, 2, yellow);
        fill(left - 3, top - 3, 2, f->height + 6, yellow);
        fill(left + f->width + 1, top - 3, 2, f->height + 6, yellow);
    }
    sprite("PIECES", frame, left + f->width / 2, top + f->height / 2);
}

int editor_changed(void){
    return last_selected!=selected || last_notice!=notice;
}

void editor_draw(const App *a) {
    last_selected=selected;
    last_notice=notice;
    const Garage *g = &a->garage;
    if (!background("GARAGE")) memset(canvas, 0, sizeof canvas);
    if (slot < 0 || slot != a->slot) {
        text_at("GARAGE DATA UNAVAILABLE", 320, 240, 2, 0xffffffff);
        return;
    }
    /* Match the editor's shelf anchors and the course's own sprite origins. */
    for (int i = 0; i < 16; ++i) {
        const Piece *p = &g->items[i];
        const Connection *c = &p->shapes[p->orientation];
        int frame = p->sprite + p->orientation;
        const PieceFrame *f = &data.frame[frame];
        draw_piece(frame, c->x + f->width / 2, c->y + f->height / 2, i == selected);
    }
    for (int i = 0; i < g->count; ++i) {
        const Placed *placed = &g->course[i];
        draw_piece(g->items[placed->kind].sprite + placed->orientation,
                   placed->x, placed->y, 0);
    }
    /* Three lamp overlays, in the draw order of the original editor. */
    sprite("GLIGHT", 0, 106, 348);
    sprite("GLIGHT", 1, 318, 310);
    sprite("GLIGHT", 2, 525, 306);
    char status[48];
    snprintf(status, sizeof status, "SLOT %d   %" PRId32 " %s", slot + 1, g->count,
             g->count == 1 ? "PIECE" : "PIECES");
    fill(406, 16, 218, 74, 0xff29180e);
    text_at(status, 515, 36, 1, 0xffffffff);
    text_at(notice ? notice : g->items[selected].name, 515, 63, 2, 0xff26dcff);
    if (touch_layout()) {
        const char *buttons[]={"BACK","ADD","UNDO","SAVE / RACE"};
        for(int i=0;i<4;i++){
            fill(i*160,428,158,51,i==3?0xff1426cb:0xff29180e);
            text_at(buttons[i],i*160+80,454,2,0xff26dcff);
        }
    } else {
        fill(0, 449, 640, 31, 0xff29180e);
#if defined(STUNT_MAC) || defined(STUNT_WINDOWS)
        const char *buttons[]={"ESC BACK",CONFIRM_KEY " ADD","DEL UNDO","SPACE RACE"};
        for(int i=0;i<4;i++)text_at(buttons[i],80+160*i,464,2,0xffffffff);
#else
        text_at(PROMPT_BUILD,
                320, 464, 2, 0xffffffff);
#endif
    }
}

void pick_piece(const App *a,int x,int y) {
    int best=55*55;
    for(int i=0;i<16;i++){
        const Piece *p=&a->garage.items[i];
        const Connection *c=&p->shapes[p->orientation];
        const PieceFrame *f=&data.frame[p->sprite+p->orientation];
        int64_t dx=(int64_t)x-c->x-f->width-f->x;
        int64_t dy=(int64_t)y-c->y-f->height-f->y;
        if (dx <= -55 || dx >= 55 || dy <= -55 || dy >= 55) continue;
        int distance=(int)(dx*dx+dy*dy);
        if(distance<best){selected=i;best=distance;notice=NULL;}
    }
}
