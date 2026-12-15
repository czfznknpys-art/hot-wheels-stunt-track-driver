/* Convert sequential, paletted course movies to full-size JPEG frames.
   Leave custom courses (absolute seek offsets) and cutscenes untouched. */
#include <stdio.h>
#include <stdlib.h>
#include <jpeglib.h>
#include "jam.c"
int main(int argc,char **argv){
    uint32_t header[4],packet[4];
    uint8_t raw[200000],indices[96000],row[1200];
    Jam jam={0};
    if(fread(header,16,1,stdin)!=1)return 1;
    unsigned w=header[1],h=header[2];
    if(w<320||w>400||h!=240)return 2;
    fwrite(header,16,1,stdout);
    struct jpeg_compress_struct c;
    struct jpeg_error_mgr err;
    c.err=jpeg_std_error(&err);
    jpeg_create_compress(&c);
    c.image_width=w;c.image_height=h;c.input_components=3;c.in_color_space=JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c,argc>1?atoi(argv[1]):55,TRUE);
    c.optimize_coding=TRUE;
    unsigned count=0;
    while(fread(packet,16,1,stdin)==1){
        unsigned length=packet[2]-16;
        if(length>sizeof raw||fread(raw,1,length,stdin)!=length)return 3;
        if(packet[0]){
            if(packet[0]==2 && (packet[3]>length||!palette(&jam,JAM_INDEX,raw,packet[3])))return 4;
            continue;
        }
        if(packet[1]!=1||!decode(raw,length,indices,NULL,w*h,1))return 5;
        unsigned char *out=NULL;
        unsigned long n=0;
        jpeg_mem_dest(&c,&out,&n);
        jpeg_start_compress(&c,TRUE);
        while(c.next_scanline<h){
            JSAMPROW line=row;
            for(unsigned x=0;x<w;x++)
                memcpy(row+3*x,jam.rgb+3*indices[c.next_scanline*w+x],3);
            jpeg_write_scanlines(&c,&line,1);
        }
        jpeg_finish_compress(&c);
        packet[1]=0x4745504au;
        packet[2]=16+n;
        fwrite(packet,16,1,stdout);
        fwrite(out,1,n,stdout);
        free(out);
        count++;
    }
    jpeg_destroy_compress(&c);
    return count!=header[3]||ferror(stdout);
}
