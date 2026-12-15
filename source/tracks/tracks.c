#include "tracks.h"
#include <stdio.h>
#include <string.h>

/* 0041a644. Registry lookup and model loading are supplied by the host. */
int track_config(TrackConfig *track, uint32_t index, const char *directory) {
    static const struct { const char *name; unsigned seconds, parameter; } tracks[] = {
        {"garg",80,0}, {"hous",75,8}, {"toys",65,0}, {"atri",65,4},
        {"atic",55,7}, {"sand",85,5}, {"base",52,2}, {"wire",80,2}
    };
    if (!directory || !directory[0]) directory="data";
    if (strlen(directory)>sizeof track->base-6) return 0;
    unsigned id=index>7 ? 0 : index;
    track->requested=index;
    track->selected=id;
    track->garage=!id;
    track->remaining_ms=track->target_ms=tracks[id].seconds*1000;
    if (id) track->parameter=tracks[id].parameter;
    snprintf(track->base,sizeof track->base,"%s\\%s",directory,tracks[id].name);
    snprintf(track->video,sizeof track->video,"%s.jam",track->base);
    snprintf(track->scene,sizeof track->scene,"%s.scn",track->base);
    return 1;
}

/* 0041c9cc reads a fixed 144000-byte payload. Decode the twelve little-endian
   fields without requiring a packed C struct or an aligned source buffer. */
int track_records(int32_t rows[3000][12], const uint8_t *data, size_t size) {
    if (!data || size<144000) return 0;
    for (int row=0;row<3000;row++) {
        for (int col=0;col<12;col++,data+=4) {
            uint32_t word=data[0]|((uint32_t)data[1]<<8)|((uint32_t)data[2]<<16)|((uint32_t)data[3]<<24);
            rows[row][col]=word<=INT32_MAX ? (int32_t)word : -1-(int32_t)~word;
        }
    }
    return 1;
}
