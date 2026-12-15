/* Input, file and presentation adapter to the existing race harness. */
#include "bridge.h"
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
        ok=b->data && fread(b->data,1,b->length,f)==b->length;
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

static int begin_course(const char *root, unsigned course, unsigned car,
                        const uint8_t *pieces) {
    static const char *tracks[] = {"GARG","HOUS","TOYS","ATRI","ATIC","SAND","BASE","WIRE"};
    race_close();
    if (course > 7 || (!course && !pieces) || !preview_load(root, car)) return 0;
    const char *track = tracks[course];
    char model[12];
    snprintf(model, sizeof model, "CAR%02u", car);
    Blob a = {0}, b = {0};
    int ok = read_data(&video, root, track, "JAM") && read_data(&a, root, track, "DAT")
          && game_open(course, car, video.data, video.length, a.data, a.length);
    discard(&a);
    if (ok && pieces) {
        ok = read_data(&a, root, track, "SCN") && game_custom(pieces, a.data, a.length);
        discard(&a);
    }
    ok=ok && read_data(&a,root,track,"SAG") && read_data(&b,root,track,"TAD")
       && live_init(a.data,a.length,b.data,b.length);
    discard(&a);discard(&b);
    for(int i=0;i<2;i++){
        ok=ok && read_data(&a,root,i?"MENU":model,"TAD") && live_bank(a.data,a.length);
        discard(&a);
    }
    if(!ok){race_close();return 0;}
    live_background();
    pending=elapsed=0; dirty=1;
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
void present_frame(uint32_t *dst) {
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
    memset(overlay,0,sizeof overlay);
    if(drop>=0)car_draw_pose(overlay,pose);
    present_frame(dst);
}

int outro_step(uint32_t *screen) {
    if (!active || delay != 0) return 0;
    int pose[6];
    int result = game_outro_frame(frame, pose);
    if (result <= 0) return result;
    memset(overlay, 0, sizeof overlay);
    car_draw_pose(overlay,pose);
    present_frame(screen);
    return 1;
}

void race_frame(uint32_t *dst,int info[15]) {
    /* Reuse the last pose between physics updates. Recomputing it also
       advances the original camera and its depth bias. */
    if(!dirty){present_frame(dst);return;}
    race_draw(dst,info,RACE_NORMAL);
    dirty=0;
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
