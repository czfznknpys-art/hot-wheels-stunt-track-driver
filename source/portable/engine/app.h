#ifndef STUNT_APP_H
#define STUNT_APP_H
#include <stdint.h>
#include <stddef.h>
#include "../../times.h"
#include "../../championship/championship.h"
#include "../../garage/garage.h"
extern const char *root_path;
extern uint32_t canvas[640*480]; /* AABBGGRR */
enum { UI_UP=1,UI_DOWN=2,UI_LEFT=4,UI_RIGHT=8,UI_OK=16,UI_BACK=32,UI_START=64,UI_SELECT=128,UI_L=256,UI_R=512,UI_SQUARE=1024,UI_TRIANGLE=2048 };
enum Page {TITLE,PRIX,TRACKS,CARS,SLOTS,EDITOR,DRIVING,PAUSED,RESULT,VICTORY,INTRO,CREDITS,QUIT,OUTRO};
enum Mode {PRACTICE,GRAND_PRIX,CUSTOM};
typedef struct {
    enum Page page;
    enum Mode mode;
    int choice,course,slot,car,stage; /* course 1..7 or 0 garage, slot 0..3, car model 1..12, stage 1..6 */
    int info[15],success,award,save_error; /* game_view, award=model ID or 0 */
    int medal,stars;
    int launching,launch_tick,gear;
    unsigned race_tick;
    unsigned outro_frames,outro_due_ms;
    unsigned tick; /* page age at the current presentation rate */
    uint32_t available[7],seconds[6]; WheelSlot wheel[12]; Times times;
    Garage garage;
    uint8_t pieces[258];
} App;
int art_init(void);
void art_close(void);
uint32_t result_color(int index);
int background(const char *name); /* basename e.g. HWTITLE */
int sprite(const char *name,int frame,int cx,int cy); /* centered */
int frames(const char *name);
void text_at(const char *text,int cx,int cy,int scale,uint32_t color); /* centered 5x7 or equivalent */
void draw_menu(const App *a);
int profile_load(App *a);
int profile_finish(App *a,int rolls,int flips,int spins,int points,int wheel_timer);
int profile_save(App *a);
int editor_open(App *a);
int editor_input(App *a,unsigned pressed); /* 0 stay, 1 saved ready to select car, -1 back to slots */
void editor_draw(const App *a);
int race_custom(const char *root,unsigned car,const uint8_t *pieces);
void race_stats(int stats[5]); /* rolls,flips,spins,points,max wheel timer */
int music_begin(const char *base); /* MENU INTRO WIN */
void menu_sound(int id);
int film_begin(const char *base);
int film_tick(unsigned tick); /* 30Hz draw canvas, 1 playing, 0 done */
void film_end(void);
int skip_fireworks(void);
int outro_step(uint32_t *screen);
int game_intro_step(void);
void game_instruments(int *logo,int *bar);
void instrument(int frame,int x,int y);
void game_launch(int gear);
void race_timed(int enabled);
int race_won(void);
int preview_load(const char *,unsigned);
int app_start(App *,const char *root,int touch);
int touch_layout(void);
unsigned app_samples(const App *);
void app_mix(const App *, int16_t stereo[3200]);
int app_open(App *a,const char *root);
int app_tick(App *a,unsigned held,unsigned pressed,uint32_t *screen);
void app_close(void);
#endif
