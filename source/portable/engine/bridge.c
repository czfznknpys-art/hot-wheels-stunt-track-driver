/* Input, file and presentation adapter to the existing race harness. */
#include "bridge.h"
#include "viewport.h"
#include "../../models/live.h"
#include "../../stream/live.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int game_open(int,int,const uint8_t*,size_t,const uint8_t*,size_t);
int game_step(int,int);
int game_custom(const uint8_t *,const uint8_t *,size_t);
void game_draw_view(uint8_t *, int *, int drop, int pose[6]);
int game_outro_frame(uint8_t *rgb, int pose[6]);
typedef struct { unsigned char *data; size_t length; } Blob;
static Blob video;
static int active,delay,elapsed,pending,dirty;
static uint8_t frame[320*240*3],overlay[640*480*4];
static int16_t last[2];
static int race_pose[6],pose_format;
#ifdef __vita__
void vita_car_center(int *x,int *y){
    *x=race_pose[0];
    *y=race_pose[1];
}
#endif
static const uint8_t *indices;
static uint32_t colors[256];

static void discard(Blob *b) {
    free(b->data);
    *b=(Blob){0};
}
static int read_data(Blob *b,const char *root,const char *base,const char *extension) {
    char path[512];
    int n=snprintf(path,sizeof path,"%s/DATA/%s.%s",root,base,extension);
    if(n<0 || n>=(int)sizeof path)return 0;
    FILE *f=fopen(path,"rb");
    if(!f){fprintf(stderr,"Missing %s\n",path);return 0;}
    long end=fseek(f,0,SEEK_END)?-1:ftell(f);
    int ok=0;
    if(end>0 && end<=80*1024*1024 && !fseek(f,0,SEEK_SET)){
        b->length=(size_t)end;
        b->data=malloc(b->length);
        size_t done=0;
        while(b->data && done<b->length){
            size_t n=b->length-done;
#ifdef __vita__
            /* Bound each storage request while the loading mixer runs. */
            if(n>128*1024)n=128*1024;
#endif
            size_t got=fread(b->data+done,1,n,f);
            if(!got)break;
            done+=got;
        }
        ok=done==b->length;
    }
    fclose(f);
    return ok;
}
void race_close(void) {
    active=0;
    live_close();
    car_unload();
    discard(&video);
}
int preview_load(const char *root, unsigned car) {
    if (!root || car < 1 || car > 12) return 0;
    char model[12], filename[16];
    snprintf(model, sizeof model, "CAR%02u", car);
    snprintf(filename, sizeof filename, "%s.MMD", model);
    Blob a = {0}, b = {0};
    int ok = read_data(&a, root, model, "BMP") && read_data(&b, root, model, "MMD")
          && car_load(filename, a.data, a.length, b.data, b.length);
    discard(&a);
    discard(&b);
    return ok;
}

static void (*load_music)(int);
void race_load_music(void (*callback)(int)){load_music=callback;}

static int begin_course(const char *root, unsigned course, unsigned car,
                        const uint8_t *pieces) {
    static const char *tracks[] = {"GARG","HOUS","TOYS","ATRI","ATIC","SAND","BASE","WIRE"};
    if(course>7 || (!course && !pieces)){race_close();return 0;}
    /* On restart release the previous course first. On menu entry keep
       the old mixer alive exclusively for the loading producer. */
    int from_menu=!active && load_music;
    if(!from_menu)race_close();
    else {car_unload();discard(&video);}
    const char *track=tracks[course];
    char model[12];
    snprintf(model,sizeof model,"CAR%02u",car);
    Blob dat={0},scene={0},music={0},banks[3]={{0}};
    /* Finish all storage I/O before handing the mixer back. In particular,
       the car and menu banks previously loaded after the fade-out. */
    if(from_menu)load_music(1);
    int ok=preview_load(root,car) && read_data(&video,root,track,"JAM")
          && read_data(&dat,root,track,"DAT")
          && (!pieces || read_data(&scene,root,track,"SCN"))
          && read_data(&music,root,track,"SAG")
          && read_data(&banks[0],root,track,"TAD")
          && read_data(&banks[1],root,model,"TAD")
          && read_data(&banks[2],root,"MENU","TAD");
    if(from_menu){
        load_music(0);
        live_close();
    }
    ok=ok && game_open(course,car,video.data,video.length,dat.data,dat.length);
    discard(&dat);
    if(ok && pieces)ok=game_custom(pieces,scene.data,scene.length);
    discard(&scene);
    ok=ok && live_init(music.data,music.length,banks[0].data,banks[0].length);
    discard(&music);
    discard(&banks[0]);
    for(int i=1;i<3;i++){
        ok=ok && live_bank(banks[i].data,banks[i].length);
        discard(&banks[i]);
    }
    if(!ok){race_close();return 0;}
    live_background();
    pending=elapsed=0; dirty=1; pose_format=0;
    last[0]=last[1]=0;
    delay=60;
    active=1;
    return 1;
}
int race_begin(const char *root, unsigned course, unsigned car) {
    return begin_course(root, course, car, NULL);
}

int race_custom(const char *root, unsigned car, const uint8_t *pieces) {
    return begin_course(root, 0, car, pieces);
}

int race_advance(int mask,unsigned ms) {
    if(!active)return -1;
    pending+=ms>120?120:ms;
    while(delay>0 && pending>=delay){
        pending-=delay;
        elapsed+=delay;
        dirty=1;
        delay=game_step(mask,elapsed);
    }
    return delay>0?1:delay;
}
#if defined(__vita__) || defined(RACE_CHECK)
int race_small,skip_present;
#endif
void present_frame(uint32_t *dst) {
    if(!dst)return;
    if(race_small){
        for(int y=0;y<272;y++){
            int row=y*30/17;
            const uint8_t *fg=indices?indices+row*640:NULL;
            const uint8_t *bg=frame+(row/2)*320*3;
            /* Three output pixels sample foreground columns 0,1,2
               and background columns 0,0,1 in each four-column group. */
            for(int i=0;i<160;i++,bg+=6,dst+=3){
                uint32_t left=0xff000000u|bg[0]|(bg[1]<<8)|(bg[2]<<16);
                uint32_t right=0xff000000u|bg[3]|(bg[4]<<8)|(bg[5]<<16);
                dst[0]=fg && fg[4*i]?colors[fg[4*i]]:left;
                dst[1]=fg && fg[4*i+1]?colors[fg[4*i+1]]:left;
                dst[2]=fg && fg[4*i+2]?colors[fg[4*i+2]]:right;
            }
        }
        return;
    }
    /* In wide mode each background pixel covers three screen pixels.
       Read it once and composite the two corresponding overlay pixels. */
    if(WIDE){
        for(int y=0;y<544;y++){
            int row=y*15/17;
            const uint8_t *rgb=frame+(row/2)*320*3;
            const uint8_t *fg=overlay+row*640*4;
            for(int i=0;i<320;i++,rgb+=3,fg+=8,dst+=3){
                uint32_t bg=0xff000000u|rgb[0]|(rgb[1]<<8)|(rgb[2]<<16);
                uint32_t a=bg,b=bg;
                if(fg[3])a=0xff000000u|fg[0]|(fg[1]<<8)|(fg[2]<<16);
                if(fg[7])b=0xff000000u|fg[4]|(fg[5]<<8)|(fg[6]<<16);
                dst[0]=dst[1]=a;
                dst[2]=b;
            }
        }
        return;
    }
    for(int y=0;y<540;y++){
        int row=y*8/9;
        for(int x=0;x<720;x++){
            int col=x*8/9;
            const uint8_t *p=overlay+4*(row*640+col);
            if(!p[3])p=frame+3*((row/2)*320+col/2);
            dst[(y+2)*960+x+120]=0xff000000u|p[0]|(p[1]<<8)|(p[2]<<16);
        }
    }
}
void race_draw(uint32_t *dst,int info[15],int drop) {
    if(!active)return;
    int pose[6];
    game_draw_view(frame,info,drop == RACE_NORMAL ? -1 : drop,pose);
    if(race_small){
        indices=drop>=0?car_pose_indices(pose,colors):NULL;
    }else{
        memset(overlay,0,sizeof overlay);
        if(drop>=0)car_draw_pose(overlay,pose);
    }
    present_frame(dst);
}

int outro_step(uint32_t *screen) {
    if (!active || delay != 0) return 0;
    int pose[6];
    int result = game_outro_frame(frame, pose);
    if (result <= 0) return result;
    if(race_small)indices=car_pose_indices(pose,colors);
    else{
        memset(overlay,0,sizeof overlay);
        car_draw_pose(overlay,pose);
    }
    present_frame(screen);
    return 1;
}

void race_frame(uint32_t *dst,int info[15]) {
    if(!active)return;
    /* Camera state advances once per physics update. Defer rasterization
       until presentation, even when no new step follows a skipped tick. */
    if(dirty){
        game_draw_view(frame,info,-1,race_pose);
        dirty=0;
        pose_format=0;
    }
    if(!dst)return;
    int format=race_small?1:2;
    if(pose_format!=format){
        if(race_small)indices=car_pose_indices(race_pose,colors);
        else{
            memset(overlay,0,sizeof overlay);
            car_draw_pose(overlay,race_pose);
        }
        pose_format=format;
    }
    present_frame(dst);
}
/* Exactly 1/60 second per call. Keep one input sample across blocks. */
void race_audio(int16_t out[1600]) {
    int16_t in[736*2]={last[0],last[1]};
    live_render(in+2,735);
    for(int i=0;i<800;i++){
        int at=i*147/160,frac=i*147%160;
        for(int c=0;c<2;c++)
            out[2*i+c]=(in[2*at+c]*(160-frac)+in[2*at+c+2]*frac)/160;
    }
    memcpy(last,in+1470,sizeof last);
}
