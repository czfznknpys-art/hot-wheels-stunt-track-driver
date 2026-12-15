/* English retail menu art. Only the platform text glyphs live in the executable. */
#include "app.h"
#include "../../assets/assets.h"
#include "../../sprites/sprite.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    WIDTH = 640, HEIGHT = 480, AREA = WIDTH * HEIGHT,
    MAX_BACKGROUNDS = 16, MAX_SHEETS = 64, MAX_NAME = 16,
    SHEET_BUDGET = 3 * 1024 * 1024,
    BLEND_BYTES = 16 * 256 * 256,
    MAX_FRAME = 256 * 384
};

typedef struct {
    char name[MAX_NAME];
    uint32_t colors[256];
    uint8_t *indices;
} Backdrop;

typedef struct {
    char name[MAX_NAME];
    uint32_t colors[256];
    uint8_t *bytes;
    Asp archive;
} Sheet;

static Backdrop backdrops[MAX_BACKGROUNDS];
static Sheet sheets[MAX_SHEETS];
static unsigned backdrop_count, sheet_count;
static size_t sheet_bytes;
static const Backdrop *current,*decoded;
static uint32_t background_pixels[AREA];
static uint8_t *garage_blend, *extract;
static uint8_t indexed[AREA], source[MAX_FRAME], alpha[MAX_FRAME];

static uint32_t little32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint8_t *read_menu(const char *name, const char *ext, size_t limit, size_t *length) {
    char path[512];
    if (!root_path || !name || !*name || strlen(name) >= MAX_NAME ||
        strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != strlen(name)) return NULL;
    /* The gameplay sheets live alongside the course data. Prefixing their
       basenames with HUD keeps the cache keys distinct from menu art. */
    int hud = !strcmp(ext, "ASP") && !strncmp(name, "HUD", 3) && name[3];
    int n = snprintf(path, sizeof path, "%s/%s/%s.%s", root_path,
                     hud ? "DATA" : "MENUDATA", hud ? name + 3 : name, ext);
    if (n < 0 || (size_t)n >= sizeof path) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    long size = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
    uint8_t *data = NULL;
    if (size > 0 && (size_t)size <= limit && !fseek(f, 0, SEEK_SET)) {
        *length = (size_t)size;
        data = malloc(*length);
        if (data && fread(data, 1, *length, f) != *length) {
            free(data);
            data = NULL;
        }
    }
    fclose(f);
    return data;
}

static int palette(Asset asset, uint32_t colors[256]) {
    uint8_t rgb[768];
    if (!asset_palette(asset, 0, 256, rgb, sizeof rgb)) return 0;
    for (int i = 0; i < 256; ++i)
        colors[i] = 0xff000000u | rgb[3*i] | (uint32_t)rgb[3*i+1] << 8 |
                    (uint32_t)rgb[3*i+2] << 16;
    return 1;
}

void art_close(void) {
    for (unsigned i = 0; i < backdrop_count; ++i) free(backdrops[i].indices);
    for (unsigned i = 0; i < sheet_count; ++i) free(sheets[i].bytes);
    free(garage_blend);
    free(extract);
    garage_blend = extract = NULL;
    current = decoded = NULL;
    sheet_bytes = sheet_count = backdrop_count = 0;
}

int art_init(void) {
    size_t length;
    art_close();
    garage_blend = read_menu("GARAGE", "ALF", BLEND_BYTES, &length);
    if (!garage_blend || length != BLEND_BYTES) {
        art_close();
        return 0;
    }
    /* asp_draw indexes [alpha][source][destination]. With a constant
       destination, two passes unpack both planes without a second decoder.
       The alpha plane uses one as its transparent fill, including skipped runs. */
    extract = calloc(BLEND_BYTES, 1);
    if (!extract) {
        art_close();
        return 0;
    }
    for (unsigned level = 0; level < 16; level++) {
        for (unsigned color = 0; color < 256; color++) {
            uint8_t *row = extract + (level << 16) + (color << 8);
            row[0] = (uint8_t)color;
            row[1] = (uint8_t)(level + 1);
        }
    }
    return 1;
}

static Backdrop *load_background(const char *name) {
    for (unsigned i = 0; i < backdrop_count; ++i)
        if (!strcmp(name, backdrops[i].name)) return &backdrops[i];
    if (backdrop_count == MAX_BACKGROUNDS) return NULL;
    size_t length;
    uint8_t *data = read_menu(name, "PCX", AREA * 2, &length);
    if (!data) return NULL;
    Backdrop *bg = &backdrops[backdrop_count];
    uint8_t *pixels = malloc(AREA);
    ImageSize size;
    Asset image = {data, length};
    int ok = pixels && asset_pcx(image, pixels, AREA, &size) &&
             size.width == WIDTH && size.height == HEIGHT && palette(image, bg->colors);
    free(data);
    if (!ok) {
        free(pixels);
        return NULL;
    }
    strcpy(bg->name, name);
    bg->indices = pixels;
    ++backdrop_count;
    return bg;
}

uint32_t result_color(int index) {
    return current ? current->colors[index&15] : 0xffffffffu;
}

int background(const char *name) {
    current = name ? load_background(name) : NULL;
    if (!current) return 0;
    memcpy(indexed, current->indices, AREA);
    if(decoded!=current){
        for(int i=0;i<AREA;i++)background_pixels[i]=current->colors[indexed[i]];
        decoded=current;
    }
    memcpy(canvas,background_pixels,sizeof background_pixels);
    return 1;
}

static Sheet *load_sheet(const char *name) {
    if (!name) return NULL;
    for (unsigned i = 0; i < sheet_count; ++i)
        if (!strcmp(name, sheets[i].name)) return &sheets[i];
    if (sheet_count == MAX_SHEETS) return NULL;
    size_t length;
    uint8_t *data = read_menu(name, "ASP", SHEET_BUDGET - sheet_bytes, &length);
    if (!data) return NULL;
    Sheet *sheet = &sheets[sheet_count];
    Asset file = {data, length};
    if (!asp_open(file, &sheet->archive) || !palette(file, sheet->colors)) {
        free(data);
        return NULL;
    }
    strcpy(sheet->name, name);
    sheet->bytes = data;
    sheet_bytes += length;
    ++sheet_count;
    return sheet;
}

int frames(const char *name) {
    const Sheet *sheet = load_sheet(name);
    return sheet ? (int)sheet->archive.count : 0;
}

static uint32_t composite(uint32_t dst, uint32_t src, unsigned level) {
    uint32_t out = 0xff000000u;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        unsigned a = (src >> shift) & 255;
        unsigned b = (dst >> shift) & 255;
        out |= ((level * a + (15 - level) * b + 7) / 15) << shift;
    }
    return out;
}

int sprite(const char *name, int frame, int cx, int cy) {
    const Sheet *sheet = load_sheet(name);
    Asset f;
    if (!sheet || !asp_frame(&sheet->archive, (unsigned)frame, &f) || f.size < 20) return 0;
    uint32_t w = little32(f.data+12), h = little32(f.data+16);
    int32_t ox = (int32_t)little32(f.data+4), oy = (int32_t)little32(f.data+8);
    if (!w || !h || w > WIDTH || h > HEIGHT || w*h > MAX_FRAME ||
        ox == INT32_MIN || oy == INT32_MIN) return 0;
    if (cx < -WIDTH || cy < -HEIGHT || cx >= WIDTH*2 || cy >= HEIGHT*2) return 1;
    int left = cx - (int)w/2, top = cy - (int)h/2;
    int start_x = left < 0 ? -left : 0, start_y = top < 0 ? -top : 0;
    int end_x = left + (int)w > WIDTH ? WIDTH-left : (int)w;
    int end_y = top + (int)h > HEIGHT ? HEIGHT-top : (int)h;
    if (end_x <= start_x || end_y <= start_y) return 1;
    int blended = f.data[0] & 1;
    SpriteSurface surf = {source, w*h, (int)w, 0, (int)w-1, 0, (int)h-1, extract};
    memset(source, 0, w*h);
    if (!asp_draw(&surf, f.data, f.size, -ox, -oy, ASP_NORMAL, 15, 0, 0)) return 0;
    if (blended) {
        memset(alpha, 1, w*h);
        surf.pixels = alpha;
        if (!asp_draw(&surf, f.data, f.size, -ox, -oy, ASP_NORMAL, 15, 0, 0)) return 0;
    }

    /* Garage artwork and its button sheets share indices 1..255. The ALF
       table is meaningful only when both layers use that palette. */
    int compatible = current && !memcmp(current->colors+1, sheet->colors+1,
                                        255 * sizeof(uint32_t));
    int garage = compatible && garage_blend &&
                 (!strcmp(current->name, "GARAGE") || !strcmp(current->name, "SELEDIT"));
    for (int y = start_y; y < end_y; y++) {
        int dst = (top+y)*WIDTH + left + start_x;
        for (int x = start_x; x < end_x; x++, dst++) {
            unsigned pos = y*w+x;
            uint8_t index = source[pos];
            unsigned level = blended ? alpha[pos]-1 : (index ? 15 : 0);
            if (!level) continue;
            if (level == 15) {
                canvas[dst] = sheet->colors[index];
                if (compatible) indexed[dst] = index;
            } else if (garage && current->colors[indexed[dst]] == canvas[dst]) {
                indexed[dst] = garage_blend[(level << 16) | (index << 8) | indexed[dst]];
                canvas[dst] = current->colors[indexed[dst]];
            } else {
                canvas[dst] = composite(canvas[dst], sheet->colors[index], level);
            }
        }
    }
    return 1;
}

/* Five-bit scanlines. The sixth column and eighth row separate characters. */
static const uint8_t glyph[127][7] = {
    ['!'] = {4,4,4,4,4,0,4},
    ['"'] = {10,10,10},
    ['#'] = {10,10,31,10,31,10,10},
    ['$'] = {4,15,20,14,5,30,4},
    ['%'] = {25,25,2,4,8,19,19},
    ['&'] = {12,18,20,8,21,18,13},
    [39] = {4,4,8},
    ['('] = {2,4,8,8,8,4,2},
    [')'] = {8,4,2,2,2,4,8},
    ['*'] = {0,21,14,31,14,21,0},
    ['+'] = {0,4,4,31,4,4,0},
    [','] = {0,0,0,0,0,4,8},
    ['-'] = {0,0,0,31,0,0,0},
    ['.'] = {0,0,0,0,0,6,6},
    ['/'] = {1,1,2,4,8,16,16},
    ['0'] = {14,17,19,21,25,17,14},
    ['1'] = {4,12,4,4,4,4,14},
    ['2'] = {14,17,1,2,4,8,31},
    ['3'] = {30,1,1,14,1,1,30},
    ['4'] = {2,6,10,18,31,2,2},
    ['5'] = {31,16,16,30,1,1,30},
    ['6'] = {6,8,16,30,17,17,14},
    ['7'] = {31,1,2,4,8,8,8},
    ['8'] = {14,17,17,14,17,17,14},
    ['9'] = {14,17,17,15,1,2,12},
    [':'] = {0,6,6,0,6,6,0},
    [';'] = {0,6,6,0,6,4,8},
    ['<'] = {1,2,4,8,4,2,1},
    ['='] = {0,0,31,0,31,0,0},
    ['>'] = {16,8,4,2,4,8,16},
    ['?'] = {14,17,1,2,4,0,4},
    ['@'] = {14,17,23,21,23,16,14},
    ['A'] = {14,17,17,31,17,17,17},
    ['B'] = {30,17,17,30,17,17,30},
    ['C'] = {15,16,16,16,16,16,15},
    ['D'] = {30,17,17,17,17,17,30},
    ['E'] = {31,16,16,30,16,16,31},
    ['F'] = {31,16,16,30,16,16,16},
    ['G'] = {15,16,16,23,17,17,15},
    ['H'] = {17,17,17,31,17,17,17},
    ['I'] = {14,4,4,4,4,4,14},
    ['J'] = {7,2,2,2,2,18,12},
    ['K'] = {17,18,20,24,20,18,17},
    ['L'] = {16,16,16,16,16,16,31},
    ['M'] = {17,27,21,21,17,17,17},
    ['N'] = {17,25,25,21,19,19,17},
    ['O'] = {14,17,17,17,17,17,14},
    ['P'] = {30,17,17,30,16,16,16},
    ['Q'] = {14,17,17,17,21,18,13},
    ['R'] = {30,17,17,30,20,18,17},
    ['S'] = {15,16,16,14,1,1,30},
    ['T'] = {31,4,4,4,4,4,4},
    ['U'] = {17,17,17,17,17,17,14},
    ['V'] = {17,17,17,17,17,10,4},
    ['W'] = {17,17,17,21,21,21,10},
    ['X'] = {17,17,10,4,10,17,17},
    ['Y'] = {17,17,10,4,4,4,4},
    ['Z'] = {31,1,2,4,8,16,31},
    ['['] = {14,8,8,8,8,8,14},
    [92] = {16,16,8,4,2,1,1},
    [']'] = {14,2,2,2,2,2,14},
    ['^'] = {4,10,17},
    ['_'] = {0,0,0,0,0,0,31},
    [96] = {8,4,2},
    ['a'] = {0,0,14,1,15,17,15},
    ['b'] = {16,16,30,17,17,17,30},
    ['c'] = {0,0,15,16,16,16,15},
    ['d'] = {1,1,15,17,17,17,15},
    ['e'] = {0,0,14,17,31,16,14},
    ['f'] = {6,9,8,28,8,8,8},
    ['g'] = {0,15,17,17,15,1,14},
    ['h'] = {16,16,30,17,17,17,17},
    ['i'] = {4,0,12,4,4,4,14},
    ['j'] = {2,0,6,2,2,18,12},
    ['k'] = {16,16,18,20,24,20,18},
    ['l'] = {12,4,4,4,4,4,14},
    ['m'] = {0,0,26,21,21,21,21},
    ['n'] = {0,0,30,17,17,17,17},
    ['o'] = {0,0,14,17,17,17,14},
    ['p'] = {0,30,17,17,30,16,16},
    ['q'] = {0,15,17,17,15,1,1},
    ['r'] = {0,0,22,25,16,16,16},
    ['s'] = {0,0,15,16,14,1,30},
    ['t'] = {8,8,28,8,8,9,6},
    ['u'] = {0,0,17,17,17,17,15},
    ['v'] = {0,0,17,17,17,10,4},
    ['w'] = {0,0,17,17,21,21,10},
    ['x'] = {0,0,17,10,4,10,17},
    ['y'] = {0,17,17,17,15,1,14},
    ['z'] = {0,0,31,2,4,8,31},
    ['{'] = {3,4,4,8,4,4,3},
    ['|'] = {4,4,4,4,4,4,4},
    ['}'] = {24,4,4,2,4,4,24},
    ['~'] = {0,0,8,21,2,0,0}
};

void text_at(const char *text, int cx, int cy, int scale, uint32_t color) {
    if (!text || scale <= 0 || scale > HEIGHT) return;
    int64_t x = (int64_t)cx - (int64_t)strlen(text)*3*scale;
    int64_t y = (int64_t)cy - 4*scale;
    if (y >= HEIGHT || y + 7*scale <= 0) return;
    for (; *text && x < WIDTH; ++text, x += 6*scale) {
        if (x + 5*scale <= 0) continue;
        unsigned char c = (unsigned char)*text;
        if (c < 32 || c >= 127) c = '?';
        for (int v = 0; v < 7*scale; ++v) {
            if (y+v < 0 || y+v >= HEIGHT) continue;
            uint32_t *row = canvas + (y+v)*WIDTH;
            unsigned bits = glyph[c][v/scale];
            for (int u = 0; u < 5*scale; ++u) {
                if (x+u >= 0 && x+u < WIDTH && (bits & (16u >> (u/scale))))
                    row[x+u] = color;
            }
        }
    }
}

/* The clock digits are italic and their individual origins differ. */
void instrument(int frame,int x,int y) {
    const Sheet *sheet=load_sheet("HUDMENU");
    Asset f;
    if(!sheet || !asp_frame(&sheet->archive,(unsigned)frame,&f) || f.size<20)return;
    int dx=(int32_t)little32(f.data+4),dy=(int32_t)little32(f.data+8);
    unsigned w=little32(f.data+12),h=little32(f.data+16);
    if(dx < -WIDTH || dx>WIDTH || dy < -HEIGHT || dy>HEIGHT || w>WIDTH || h>HEIGHT)return;
    sprite("HUDMENU",frame,x+dx+(int)w/2,y+dy+(int)h/2);
}
