#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "render.h"
_Static_assert(sizeof(Face)==128,"layout");

int capture(float *args,int textured,Face *out)
{
    ModelBank bank={0};
    int i=build_panels(&bank,args[0],args[1],args[2],args[3],args[4],args[5],args[6],
                       textured?calloc(1,65536):NULL,65536,128);
    assert(i==0);
    unsigned n=bank.slots[0].count;
    memcpy(out,bank.slots[0].faces,n*sizeof(Face));
    models_clear(&bank);
    return n;
}

void test_atlas(void)
{
    Renderer *r=calloc(1,sizeof *r);
    renderer_init(r);
    assert(r->scene.focal==400 && !r->scene.count);
    r->atlas_size=65536;
    r->atlas=calloc(1,r->atlas_size);
    r->scene.width=640;
    r->scene.height=480;
    r->scene.tick=55;
    assert(build_panels(&r->bank,0,20,0,32,0,0,0,NULL,0,0)==0);
    Model *m=&r->bank.slots[0];
    m->palette=calloc(1,768);
    m->palette[123]=42;
    for(int i=0;i<4;i++) {
        assert(render_tile(r,0,0,0,0,0,400)==i+1);
        Model *tile=&r->bank.slots[i+1];
        assert(tile->palette[123]==42 && tile->palette!=m->palette);
        assert(tile->faces->uv[0][1]==(i%2)*128);
        assert(tile->faces->uv[1][3]==(i/2)*128+127);
        unsigned ink=0;
        for(int y=0;y<128;y++) for(int x=0;x<128;x++)
            ink+=r->atlas[(i/2)*32768+(i%2)*128+y*256+x]!=0;
        assert(ink>500);
        assert(r->scene.tick==55 && r->scene.width==640);
    }
    assert(render_tile(r,0,0,0,0,0,400)==-1);
    renderer_shutdown(r);
    assert(!r->atlas && !r->bank.slots[4].faces);
    free(r);
}
