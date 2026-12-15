/* Single-player desktop host. Disc inputs stay owned by the calling process. */
#include "../jam.h"
#include "../tracks/tracks.h"
#include "../race/race.h"
#include <string.h>
#include <stdint.h>
#include "../driver/camera.h"
#include "../tuning/tuning.h"
#include "../stream/live.h"
static Jam video;
static Race car;
static Race outro_car;
static Camera camera;
/* Initial object position in 0041be2c, retained by 0042fb48 on -1. */
static int model_origin[3];
static int track_id;
enum OutroPhase { OUTRO_READY, OUTRO_DRIVE, OUTRO_IMPACT, OUTRO_DONE, OUTRO_ERROR };
static enum OutroPhase outro_phase;
static uint8_t pixels[2*400*240];
static int32_t rows[3000][12];
static int target, frame, finish;
enum IntroState { INTRO_FAILED, INTRO_PLAYING, INTRO_READY, LAUNCHED };
static enum IntroState intro;

/* The GARG.JAM ranges used by 0042974c. A piece switches as soon as
   the next frame reaches its end. The numbers are not inclusive. */
typedef struct { int start, end; } Segment;
static const Segment segments[] = {
    {0,43}, {44,78}, {79,123}, {124,168}, {169,250}, {251,298},
    {299,367}, {368,424}, {425,494}, {495,610}, {611,644}, {645,694},
    {695,804}, {805,903}, {904,953}, {1092,1151}, {1152,1201}, {1202,1251}
};
static uint8_t course[258];
static unsigned piece;

/* Keep one landing together. Combining the flip and spin counters from
   different jumps would grant an award that the PC game never granted. */
typedef struct {
    int rolls, flips, spins, points, wheels;
} StuntStats;
static StuntStats best;

static int stunt_rank(int rolls, int flips, int spins, int points) {
    if (flips && spins) return 3;
    if (points > 12) return 2;
    return rolls != 0;
}

static void game_event(int kind, int id) {
    /* race_score plays a cue after tallying partial turns and before
       it spends the points. In-flight rotation sounds are not landings. */
    if (kind == RACE_SOUND && id >= 8 && id <= 17 && car.air_frames > 8 &&
        car.clearance <= 0 && car.y < 0x19000 && car.points) {
        int rank = stunt_rank(car.rolls, car.flips, car.spins, car.points);
        int previous = stunt_rank(best.rolls, best.flips, best.spins, best.points);
        if (rank > previous || (rank == previous && car.points > best.points))
            best = (StuntStats){car.rolls, car.flips, car.spins, car.points, best.wheels};
    }
    live_event(kind, id);
}

void race_stats(int stats[5]) {
    stats[0] = best.rolls;
    stats[1] = best.flips;
    stats[2] = best.spins;
    stats[3] = best.points;
    stats[4] = best.wheels;
}

void race_deadline(int milliseconds){
    target=car.target_ms=car.remaining=milliseconds;
}

void race_timed(int enabled) {
    car.timed = enabled && !car.mode;
}

int race_won(void) {
    return car.end && !car.expired;
}

int game_open(int id,int model,const uint8_t *jam,size_t size,const uint8_t *dat,size_t length) {
    TrackConfig config={0};
    if(!track_config(&config,id,"data") || !track_records(rows,dat,length) ||
       !jam_open(&video,jam,size,pixels,sizeof pixels) || video.width<320 || video.width>400 ||
       video.height!=240 || video.frames>2992 || !jam_set_reservation(&video,0))return 0;
    track_id = id;
    camera = (Camera){0};
    model_origin[0] = 320;
    model_origin[1] = 360;
    model_origin[2] = 200;
    outro_phase = OUTRO_READY;
    target=config.target_ms;
    finish=video.frames-1;
    for(int i=0;i<finish;i++) if(rows[i][6]==14)finish=i;
    intro = INTRO_PLAYING;
    best = (StuntStats){0};
    car=(Race){.event=game_event,.lane=40,.width=2048,.top=24000,.thrust=400,.ramp_scale=100,
        .coast_low=30,.coast_high=65,.max_rate=128,.accel=8,.pitch_step=32,.roll_step=32,
        .engine_enabled=1,.advance=1,.target_ms=target,.remaining=target,.car_type=model};
    tune_car(&car,model);
    race_spawn(&car);
    frame=0;
    return jam_read(&video,JAM_INDEX,0);
}

int game_custom(const uint8_t *pieces, const uint8_t *cache, size_t length) {
    if (!pieces || !cache || length != 8192 || video.frames != 1252) return 0;
    int total = 0;
    unsigned count = 0;
    while (count < sizeof course && pieces[count] != 255) {
        unsigned type = pieces[count];
        if (type >= sizeof segments / sizeof segments[0]) return 0;
        total += segments[type].end - segments[type].start;
        course[count++] = type;
    }
    if (!count || count == sizeof course || course[count-1] != 17) return 0;
    course[count] = 255;

    /* game_open already decoded frame zero and installed the palette.
       GARG.SCN contains absolute offsets into the JAM, in little endian. */
    for (unsigned i = 0; i < video.frames; ++i) {
        const uint8_t *p = cache + 4*i;
        uint32_t offset = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
        if (offset < 16 || offset > video.length-16) return 0;
        video.offsets[i] = offset;
    }
    car.mode = 1;
    car.frame = segments[course[0]].start;
    frame = 0;
    piece = 0;
    finish = total;
    return jam_read(&video, JAM_SEEK, car.frame);
}

/* 0042974c reads the JAM image before testing the following DAT row.
   The host paces each negative row at 33 ms without charging race time. */
static int intro_read(void) {
    if (frame + 1 >= finish || !jam_read(&video, JAM_INDEX, frame + 1)) {
        intro = INTRO_FAILED;
        return 0;
    }
    ++frame;
    return 1;
}

int game_intro_step(void) {
    if (car.mode || intro == INTRO_READY || intro == LAUNCHED) return 0;
    if (intro == INTRO_FAILED || !intro_read()) return -1;
    car.frame = frame + 1;
    car.start_flag = 0;
    if (rows[car.frame][6] < 0) return 1;
    intro = INTRO_READY;
    return 0;
}

void game_launch(int gear) {
    if (car.mode || intro == LAUNCHED) return;
    while (intro == INTRO_PLAYING) game_intro_step();
    if (intro == INTRO_FAILED || !intro_read()) return;
    /* 0042c8dc drops the car in six-pixel steps until it passes 330.
       The frame driver advances once more before entering the race loop. */
    car.frame = frame + 1;
    car.y = 336 * 256;
    car.clearance = 1;
    car.start_flag = car.engine_enabled = 1;
    car.gear = gear;
    car.axis = 320;
    car.axis_y = 240;
    car.analog = car.roll_first = 0;
    intro = LAUNCHED;
}

static void track_row(Race *s, int i) {
    s->track_curve=rows[i][0];s->track_left=rows[i][1];s->track_right=rows[i][2];
    s->reserved=rows[i][3];
    s->ramp=rows[i][4];s->ground=rows[i][5];s->code=rows[i][6];
    s->track_pitch=rows[i][7];s->track_roll=rows[i][8];s->next_code=rows[i+1][6];
    for(int k=0;k<3;k++)s->ahead[k]=rows[i+2*k+2][0];
}

int game_step(int bits,int clock) {
    if (intro == INTRO_FAILED) return -1;
    Race *s=&car;
    s->ticks=s->clock_ms=clock;
    s->seed=(int32_t)((uint32_t)s->seed*4u+s->parity+(uint32_t)clock);
    if(s->finished || s->expired || frame>=finish)return 0;
    if(s->crashed){
        race_impact_frame(s);
        /* 0042c584 charges 33 ms per impact frame, then one second.
           Keep the desktop practice adapter's original frame cadence. */
        if (s->timed) s->elapsed_ms += 33;
        if (!s->crashed) {
            if (s->timed) s->elapsed_ms += 1000;
            race_spawn(s);
            s->lane = 40;
        }
        return s->timed ? 33 : 17;
    }
    int i;
    if (s->mode) {
        if (!jam_read(&video, JAM_SEEK, s->frame)) return -1;
        ++frame;
        i = s->frame + 1;
        if (i >= segments[course[piece]].end) {
            ++piece;
            if (course[piece] == 255) {
                /* The terminal marker maps back to row zero before motion. */
                i = 0;
                s->end = 1;
            } else {
                i = segments[course[piece]].start;
            }
        }
    } else {
        if (!jam_read(&video, JAM_INDEX, ++frame)) return -1;
        i = frame + 1;
    }
    s->frame=i;
    s->parity++;
    if(i>100)s->gear=0;
    s->arrows[0]=bits&2;
    s->arrows[8]=bits&4;
    s->arrows[3]=bits&1;
    s->arrows[5]=bits&8;
    s->action_a=bits&16;
    s->action_c=bits&32;
    track_row(s, i);
    if(s->code==17)s->elapsed_ms+=2000;
    s->remaining=target-s->elapsed_ms;
    race_input(s);
    int balancing = s->two_wheel;
    race_motion(s);
    if (balancing && !s->two_wheel && s->wheel_timer > best.wheels)
        best.wheels = s->wheel_timer;
    if (s->expired || s->end) return 0;
    return s->finished ? 0 : s->interval;
}
#ifdef __EMSCRIPTEN__
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 400
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STB_IMAGE_IMPLEMENTATION
#include "../web/hosted/stb_image.h"
#endif

static void draw_background(uint8_t *rgb, int crop) {
    if(crop<0)crop=0;
    if(crop>(int)video.width-320)crop=video.width-320;
#ifdef __EMSCRIPTEN__
    /* Decode only displayed frames, keeping camera cropping and car/HUD
       composition identical to the original paletted path. */
    if(video.jpeg){
        int width,height,channels;
        unsigned char *pixels=stbi_load_from_memory(video.jpeg,video.jpeg_size,
                                                    &width,&height,&channels,3);
        if(pixels && width==(int)video.width && height==240){
            for(int y=0;y<240;y++)memcpy(rgb+y*960,pixels+3*(y*width+crop),960);
        }else memset(rgb,0,240*960);
        stbi_image_free(pixels);
        return;
    }
#endif
    for(int j=0;j<240;j++)for(int k=0;k<320;k++){
        unsigned index=video.slot[0][j*video.width+crop+k];
        memcpy(rgb,video.rgb+3*index,3);rgb+=3;
    }
}

/* 004180d4 draws the position and tilt prepared at the end of the
   preceding display call. Yaw is sampled now and rounded down to 32 units.
   0041929c then advances the camera for the following display call. */
static void display_pose(Race *s, int pose[6]) {
    Camera previous = camera;
    camera_frame(&camera, s);
    if (!previous.count) previous = camera;
    int turn = (s->yaw >> 5) * 32;
    if (previous.x != -1) model_origin[0] = previous.x;
    if (previous.y + 30 != -1) model_origin[1] = previous.y + 30;
    if (previous.z != -1) model_origin[2] = previous.z;
    pose[0] = model_origin[0];
    pose[1] = model_origin[1];
    pose[2] = previous.pitch ? previous.pitch : 100;
    pose[3] = previous.roll - turn / 100;
    pose[4] = previous.heading - turn;
    pose[5] = s->start_flag > 0 ? model_origin[2] : 0;
}

/* game_open accepts only the full-height, 320..400 pixel JAMs. */
static int game_crop(const Race *s) {
    if (video.width == 400) return s->lane;
    int border = 200 - (int)video.width/2;
    int crop = s->lane - border, last = 79 - 2*border;
    return crop < last ? crop : last;
}

void game_draw_view(uint8_t *rgb, int *info, int drop, int pose[6]) {
    Race *s=&car;
    int saved_y = s->y, visible = s->start_flag;
    camera.launch = drop >= 0;
    if (camera.launch) {
        s->y = (drop < 56 ? drop*6 : 336) * 256;
        s->start_flag = 1;
    }
    display_pose(s, pose);
    s->y = saved_y;
    s->start_flag = visible;
    draw_background(rgb, game_crop(s));
    int values[]={s->lateral >> 8,s->trail_y,s->pitch,s->roll,s->yaw,s->display_speed,frame,finish,
        s->elapsed_ms,s->crashes,s->tricks,s->crashed,s->clearance,target,s->points};
    memcpy(info,values,sizeof values);
}

void game_view(uint8_t *rgb,int *info) {
    int pose[6];
    game_draw_view(rgb, info, -1, pose);
}

int game_pitch_ready(void) { return car.flag_7458 || car.roll_first; }

/* 0041929c, frame selection for the English MENU.ASP instrument strip.
   Logo tables at 00480508, 0048052c and 00480550 have eight active phases. */
void game_instruments(int *logo,int *bar) {
    static const unsigned char cycle[][8]={
        {16,16,15,15,15,16,16,16},
        {16,16,15,14,14,15,16,16},
        {16,15,16,15,16,15,16,15}
    };
    int level=car.display_speed/3;
    if(level>28)level=(level>31?34:30)+(car.frame&3);
    *bar=28+(level<0?0:level>35?35:level);
    *logo=16;
    if(car.combo && car.tricks>=50)
        *logo=cycle[(car.tricks>=75)+(car.tricks>=100)][car.frame&7];
}

/* Continue the 0042974c playback loop after event 14. The desktop adapter
   has already published the result, so operate on a separate car. */
int game_outro_frame(uint8_t *rgb, int pose[6]) {
    if (car.mode || !race_won() || outro_phase == OUTRO_DONE) return 0;
    if (outro_phase == OUTRO_ERROR) return -1;
    Race *s = &outro_car;
    if (outro_phase == OUTRO_READY) {
        *s = car;
        s->event = live_event;
        s->keys = 0;
        s->analog = 0;
        outro_phase = OUTRO_DRIVE;
    }
    if ((unsigned)s->frame >= video.frames) {
        outro_phase = OUTRO_DONE;
        return 0;
    }
    /* 00418018 enters the tumbling sequence at the first negative row.
       Course 7 is eligible but the English WIRE data ends before a marker. */
    if (outro_phase == OUTRO_DRIVE && rows[s->frame][6] < 0) {
        if (track_id != 1 && track_id != 4 && track_id != 6 && track_id != 7) {
            outro_phase = OUTRO_DONE;
            return 0;
        }
        s->start_flag = s->crashed = 1;
        s->impact[5] = 40;
        s->impact[4] = -2;
        s->pitch_drift = -140;
        outro_phase = OUTRO_IMPACT;
    }
    if (outro_phase == OUTRO_IMPACT) {
        /* 00417e60 tests the old row before reading and the next row after. */
        race_impact(s);
        if (rows[s->frame][6] == 22) {
            s->start_flag = 0;
            live_event(RACE_STOP, 0);
            race_sound(s, 54);
        }
        if (rows[s->frame][6] == 21) s->impact[4] = 40;
    }
    if (!jam_read(&video, JAM_INDEX, s->frame)) {
        outro_phase = OUTRO_ERROR;
        return -1;
    }
    ++s->frame;
    ++s->parity;
    s->advance = 1;
    track_row(s, s->frame);
    if (outro_phase == OUTRO_IMPACT) {
        race_track_event(s);
        if (s->code < 0) outro_phase = OUTRO_DONE;
    } else {
        race_motion(s);
    }

    camera.launch = 0;
    display_pose(s, pose);
    draw_background(rgb, game_crop(s));
    return 1;
}

/* The original waits until the clock is strictly past the deadline.
   The next negative row starts a separate 30 ms deadline at 00417e60. */
int game_outro_delay(void) {
    if (car.mode || !race_won() || outro_phase == OUTRO_DONE ||
        outro_phase == OUTRO_ERROR) return 0;
    const Race *s = outro_phase == OUTRO_READY ? &car : &outro_car;
    if ((unsigned)s->frame >= video.frames) return 0;
    if (outro_phase == OUTRO_IMPACT) return 26;
    if (rows[s->frame][6] < 0)
        return track_id == 1 || track_id == 4 || track_id == 6 || track_id == 7 ? 31 : 0;
    return s->interval + 1;
}
