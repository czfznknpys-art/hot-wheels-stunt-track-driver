/* Standalone comparison fixture, excluded from game builds. */
#include "early.c"
static uint32_t services;
static void frame_event(FrameView *view, RenderStage step) {
    (void)view;
    services=services*8+step+1;
}
void compare_frame(const int *args,const Motion *motion,const Pixel *geometry,
                   const Pixel *jam,const Pixel *rgb,Pixel *pixels,Instance *instances,int *result) {
    static ModelBank bank;
    static Scene scene;
    Face face;
    memcpy(&face,geometry+4,sizeof face);
    bank.slots[0].count=1;
    bank.slots[0].faces=&face;
    services=0;
    memset(&scene,0,sizeof scene);
    memcpy(scene.objects,instances,10*sizeof(Instance));
    scene.focal=280;
    scene.tick=13;
    FrameView v={
        .last=args[0],.rebuild=args[1],.previous_rate=args[2],.initialized=args[3],
        .backdrop=args[4],.background_enabled=args[5],.extras=args[6],
        .visible=args[7],.flip=args[8],.small=args[9],.frame=args[10],.length=8,
        .lane=7,.pitch=320,.speed=args[11],.rate=args[12],
        .car=0,.shadow=1,.extra_left=2,.extra_right=3,.background=4,.car_model=0,
        .motion=motion,.geometry=geometry,.jam=jam,.rgb=rgb,
        .pixels=pixels,.scene=&scene,.models=&bank,.service=frame_event
    };
    memcpy(v.orientation,args+13,12);
    memcpy(v.position,args+16,24);
    memcpy(v.saved,args+22,12);
    memcpy(&v.camera,args+25,40);
    early_render(&v);
    memcpy(instances,scene.objects,10*sizeof(Instance));
    memcpy(result,v.saved,12);
    memcpy(result+3,&v.camera,24);
    result[9]=v.last;
    result[10]=v.rebuild;
    result[11]=v.previous_rate;
    result[12]=v.initialized;
    result[13]=v.rate;
    result[14]=v.speed_step;
    result[15]=scene.focal;
    result[16]=scene.tick;
    result[17]=services;
    result[18]=v.rotated!=NULL;
    result[19]=scene.width;
    result[20]=scene.height;
    result[21]=scene.culling;
}
#include "display.inc"
