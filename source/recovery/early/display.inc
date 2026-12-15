/* Record DirectDraw requests in the same order as the x86 callback fixture.
   The object handles are synthetic and never dereferenced. */
#define TOKEN(n) ((void *)(uintptr_t)(0x730000+4*(n)))
static int *trace;
static Display display;
static int attempts_done,failures,coop_failure,surface_failure,attach_failure;

static void record(int value) { *trace++=value; }
static void record_object(void *p) { record((int)(uintptr_t)p); }
static void release_object(void *obj) { record(1); record_object(obj); }
static void notify_display(Notice kind,const char *message) {
    record(2); record(kind);
    if (message) while (*message) record(*message++);
}
static int make_draw(int driver,void **ptr) {
    ++attempts_done;
    record(3); record(driver);
    *ptr=TOKEN(0);
    return 0;
}
static int get_extended(void *draw,const uint8_t *id,void **ext) {
    record(4); record_object(draw);
    for (int i=0;i<16;i++) record(id[i]);
    *ext=TOKEN(1);
    return 0;
}
static int cooperate(void *draw,int window,int flags) {
    record(5); record_object(draw); record(window); record(flags);
    return attempts_done==coop_failure;
}
static int mode_basic(void *draw,int w,int h,int bits) {
    record(6); record_object(draw); record(w); record(h); record(bits);
    return attempts_done<=failures;
}
static int mode_extended(void *draw,int w,int h,int bits,int refresh,int flags) {
    int rc=mode_basic(draw,w,h,bits);
    record(refresh); record(flags);
    return rc;
}
static int make_surface(void *draw,const SurfaceRequest *desc,void **front) {
    record(7); record_object(draw);
    memcpy(trace,desc,sizeof *desc);
    trace+=sizeof *desc/sizeof *trace;
    if (!surface_failure) *front=TOKEN(2);
    return surface_failure;
}
static int get_attached(void *front,int flags,void **back) {
    record(8); record_object(front); record(flags);
    if (attach_failure==2) display.h=480;
    if (!attach_failure) *back=TOKEN(3);
    return attach_failure;
}
static void retain(void *front) { record(9); record_object(front); }
static void discard(void *p) { record(10); record_object(p); }
static void *allocate_pixels(size_t size) { record(11); record((int)size); return TOKEN(6); }

int display_case(int *out,int w,int h,int fail,int coop,int surface,int attach,int cached) {
    trace=out;
    attempts_done=0;
    failures=fail;
    coop_failure=coop;
    surface_failure=surface;
    attach_failure=attach;
    display=(Display){
        .w=cached ? w : 0,.h=cached ? h : 0,
        .palette=TOKEN(4),.front=TOKEN(2),.draw=TOKEN(0),.draw2=TOKEN(1),
        .screen={.pixels=TOKEN(5)},.window=42,.timer=1,.hidden=1,
        .release=release_object,.notice=notify_display,
        .create=make_draw,.query=get_extended,.cooperative=cooperate,
        .basic_mode=mode_basic,.extended_mode=mode_extended,
        .surface=make_surface,.attached=get_attached,.add_ref=retain,
        .allocate=allocate_pixels,.discard=discard
    };
    early_mode(&display,w,h);
    record(display.screen.w); record(display.screen.h);
    record(display.w); record(display.h);
    record(display.screen.clip.left); record(display.screen.clip.right);
    record(display.screen.clip.top); record(display.screen.clip.bottom);
    record_object(display.draw); record_object(display.draw2); record_object(display.front);
    record_object(display.back); record_object(display.palette); record_object(display.screen.pixels);
    return (int)(trace-out);
}
#undef TOKEN
