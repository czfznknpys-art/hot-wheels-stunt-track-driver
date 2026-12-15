/* JAM cutscenes and menu audio. The app supplies a 30 Hz clock and drains
   the common stereo device independently of the 20 Hz movie decoder. */
#include "app.h"
#include "../../jam.h"
#include "../../race/race.h"
#include "../../stream/live.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    FILM_WIDTH = 320, FILM_HEIGHT = 240, FILM_FPS = 20, APP_HZ = 30,
    JAM_HEADER = 16, PALETTE_CHUNK = 2,
    /* The largest complete frame packet in INTRO and WIN is 62,001 bytes. */
    PACKET_CAPACITY = 128 * 1024,
    AUDIO_LIMIT = 4 * 1024 * 1024
};

static struct {
    FILE *file;
    Jam jam;
    unsigned next;
    int intro;
    uint8_t pixels[2 * FILM_WIDTH * FILM_HEIGHT];
    uint8_t packet[PACKET_CAPACITY];
} film;

static FILE *open_data(const char *base, const char *extension)
{
    char path[512];
    if (!root_path || !base) return NULL;
    int n = snprintf(path, sizeof path, "%s/DATA/%s.%s", root_path, base, extension);
    if (n < 0 || n >= (int)sizeof path) return NULL;
    return fopen(path, "rb");
}

/* Keep only the two menu audio sources across races. The mixer takes
   its own writable copy. Release the cache when the app closes. */
static struct { uint8_t *bytes; size_t size; } menu_audio[2];

void release_menu_audio(void){
    for(int i=0;i<2;i++)free(menu_audio[i].bytes);
    memset(menu_audio,0,sizeof menu_audio);
}

static int load_sound(const char *base, const char *extension, int bank)
{
    int cache=!strcmp(base,"MENU") && !strcmp(extension,bank?"TAD":"SAG");
    if(cache && menu_audio[bank].bytes){
        const uint8_t *data=menu_audio[bank].bytes;
        size_t size=menu_audio[bank].size;
        return bank ? live_bank(data,size) : live_init(data,size,NULL,0);
    }
    FILE *file = open_data(base, extension);
    if (!file) return 0;
    int ok = 0;
    long size = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
    if (size > 0 && size <= AUDIO_LIMIT && !fseek(file, 0, SEEK_SET)) {
        uint8_t *data = malloc(size);
        if (data && fread(data, 1, size, file) == (size_t)size) {
            /* The device retains its own copy of the source bytes. */
            ok = bank ? live_bank(data, size) : live_init(data, size, NULL, 0);
        }
        if(cache && ok){
            menu_audio[bank].bytes=data;
            menu_audio[bank].size=size;
        }else free(data);
    }
    fclose(file);
    return ok;
}

int music_begin(const char *base)
{
    live_close();
    if (!base) return 0;
    /* The full-rate tracks match the 20 Hz movie lengths. */
    int playing = load_sound(base, "SAG", 0) || load_sound(base, "SIG", 0);
    if (!strcmp(base, "MENU")) {
        /* Keep button sounds available even if the music file is missing. */
        if (!playing) live_init(NULL, 0, NULL, 0);
        if (!load_sound(base, "TAD", 1)) load_sound(base, "TID", 1);
        live_background();
    }
    return playing;
}

void menu_sound(int id)
{
    live_event(RACE_SOUND, id);
}

void film_end(void)
{
    if (film.file) {
        fclose(film.file);
        film.file = NULL;
        live_close();
    }
}

int film_begin(const char *base)
{
    film_end();
    film.file = open_data(base, "JAM");
    if (!film.file) return 0;
    setvbuf(film.file,NULL,_IOFBF,128*1024);
    if (fread(film.packet, 1, JAM_HEADER, film.file) != JAM_HEADER ||
        !jam_open(&film.jam, film.packet, JAM_HEADER, film.pixels, sizeof film.pixels) ||
        film.jam.width != FILM_WIDTH || film.jam.height != FILM_HEIGHT ||
        !music_begin(base)) {
        film_end();
        return 0;
    }
    film.next = 0;
    film.intro = !strcmp(base,"INTRO");
    return 1;
}

static uint32_t read_le32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

/* Stage only the palette updates and compressed data for the next frame.
   Preserve the alternating decoded slots across packets for reference runs. */
static int read_frame(void)
{
    size_t used = 0;
    uint32_t kind;
    do {
        if (sizeof film.packet - used < JAM_HEADER) return 0;
        uint8_t *chunk = film.packet + used;
        if (fread(chunk, 1, JAM_HEADER, film.file) != JAM_HEADER) return 0;
        kind = read_le32(chunk);
        uint32_t length = read_le32(chunk + 8);
        if (length < JAM_HEADER || length > sizeof film.packet - used) return 0;
        size_t payload = length - JAM_HEADER;
        if (fread(chunk + JAM_HEADER, 1, payload, film.file) != payload) return 0;
        used += length;
    } while (kind == PALETTE_CHUNK);
    film.jam.cursor = 0;
    film.jam.length = used;
    return jam_read(&film.jam, JAM_ALTERNATE, film.next);
}

int film_draw(unsigned tick, uint32_t *wide)
{
    if (!film.file) return 0;
    /* 00413d44 uses milliseconds * 20. Keep fractional ticks across frames. */
    unsigned frame = (uint64_t)tick * FILM_FPS / APP_HZ;
    if (frame >= film.jam.frames || frame + 1 < film.next) return 0;
    while (film.next <= frame) {
        if (!read_frame()) return 0;
        ++film.next;
    }

    uint32_t colors[256];
    for (unsigned i = 0; i < 256; ++i) {
        const uint8_t *rgb = film.jam.rgb + 3 * i;
        colors[i] = 0xff000000u | rgb[0] | rgb[1] << 8 | rgb[2] << 16;
    }
    const uint8_t *src = film.jam.slot[frame & 1];
    if(wide){
        uint32_t line[960];
        int last=-1;
        for(int y=0;y<544;y++){
            /* INTRO.JAM uses rows 20 through 215. Keep the whole
               horizontal image and leave the WIN movie unchanged. */
            int sy=film.intro?20+y*196/544:y*15/34;
            if(sy!=last){
                for(int x=0;x<320;x++){
                    uint32_t c=colors[src[sy*320+x]];
                    line[3*x]=line[3*x+1]=line[3*x+2]=c;
                }
                last=sy;
            }
            memcpy(wide+y*960,line,sizeof line);
        }
        return 1;
    }
    for (int y = 0; y < FILM_HEIGHT; ++y) {
        uint32_t *row = canvas + 2 * y * 640;
        for (int x = 0; x < FILM_WIDTH; ++x) {
            uint32_t color = colors[*src++];
            row[2 * x] = row[2 * x + 1] = color;
        }
        memcpy(row + 640, row, 640 * sizeof *row);
    }
    return 1;
}

int film_tick(unsigned tick){return film_draw(tick,NULL);}
