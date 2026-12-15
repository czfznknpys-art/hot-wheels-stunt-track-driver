#pragma once
/* Front and rear contacts are sampled at display rate. Rotation advances only when
   the game advances physics, in 4096 units per turn. */
typedef struct { int id,x,y; unsigned time; } AirContact;
static struct {
    AirContact points[SCE_TOUCH_MAX_REPORT+1];
    unsigned count,last_move;
    int owner,tracking,roll,pitch,caught;
    int pending_roll,pending_pitch;
} drag_air;
static int stick_roll,stick_pitch;

static int flick_speed(int delta,unsigned elapsed){
    if(delta>-6 && delta<6)return 0;
    if(elapsed<8000)elapsed=8000;
    int speed=delta*52000/(int)elapsed;
    /* Leave room below the 1024-unit scoring quadrant. */
    return speed>800?800:speed< -800?-800:speed;
}

/* A finger often slows in the last sample before lift. Follow acceleration
   and reversals immediately, but ease off over a short trailing window. */
static int flick_tail(int previous,int speed,unsigned dt){
    if(previous*speed<0 || speed*speed>=previous*previous || dt>=60000u)return speed;
    return speed+(previous-speed)*(int)(60000u-dt)/60000;
}

/* Friction per physics step. Light nudges settle quickly, strong throws
   retain more of their speed. Always converge to zero without reversing. */
static int coast(int velocity){
    int magnitude=velocity<0?-velocity:velocity;
    int loss=9+magnitude/36;
    if(magnitude<=loss)return 0;
    return velocity<0?velocity+loss:velocity-loss;
}

/* A drag controls the angle, a release controls angular velocity.
   Limit each physics step to less than a quarter turn for stunt scoring. */
static int drag_angle(int distance){
    return distance>900?900:distance< -900?-900:distance;
}

static void rear_motion(const SceTouchData *data,unsigned now){
    AirContact next[SCE_TOUCH_MAX_REPORT+1];
    unsigned count=0;
    int owner_present=0,new_contact=-1;
    unsigned rear=data->reportNum<SCE_TOUCH_MAX_REPORT?data->reportNum:SCE_TOUCH_MAX_REPORT;
    for(unsigned i=0;i<rear+(unsigned)front_air.active;i++){
        int front=i==rear;
        int id=front?256+front_air.owner:data->report[i].id;
        int x=front?front_air.x:data->report[i].x;
        int y=front?front_air.y:data->report[i].y;
        AirContact p={id,x,y,now};
        unsigned j=0;
        while(j<drag_air.count && drag_air.points[j].id!=id)j++;
        if(j==drag_air.count)new_contact=id;
        else if(!drag_air.tracking || id==drag_air.owner){
            AirContact old=drag_air.points[j];
            int dx=x-old.x,dy=y-old.y;
            if(drag_air.tracking || dx*dx+dy*dy>=16*16){
                int continuing=drag_air.tracking;
                drag_air.tracking=owner_present=1;
                drag_air.owner=id;
                if(dx*dx+dy*dy>=6*6){
                    /* Accumulate touch samples until the next physics tick. */
                    drag_air.pending_roll=drag_angle(drag_air.pending_roll-3*dx);
                    drag_air.pending_pitch=drag_angle(drag_air.pending_pitch+3*dy);
                    unsigned dt=now-old.time;
                    unsigned tail=continuing && !drag_air.caught?
                                  now-drag_air.last_move:60000u;
                    drag_air.roll=flick_tail(drag_air.roll,flick_speed(-dx,dt),tail);
                    drag_air.pitch=flick_tail(drag_air.pitch,flick_speed(dy,dt),tail);
                    drag_air.last_move=now;
                    drag_air.caught=0;
                }else if(now-drag_air.last_move>=50000u){
                    drag_air.pitch=drag_air.roll=0;
                    drag_air.caught=1;
                }else p=old;
            }else if(now-old.time<80000u)p=old;
        }
        next[count++]=p;
    }
    if(!owner_present){
        if(drag_air.tracking && now-drag_air.last_move>=50000u)
            drag_air.roll=drag_air.pitch=0;
        drag_air.tracking=0;
        if(new_contact>=0 && (drag_air.pitch || drag_air.roll || new_contact>=256)){
            drag_air.roll=drag_air.pitch=0;
            drag_air.pending_roll=drag_air.pending_pitch=0;
            drag_air.caught=1;
            drag_air.owner=new_contact;
        }
        /* A resting rear grip must not extend a catch after the tap lifts. */
        if(drag_air.caught){
            int held=0;
            for(unsigned i=0;i<count;i++)if(next[i].id==drag_air.owner)held=1;
            if(!held)drag_air.caught=0;
        }
    }
    memcpy(drag_air.points,next,count*sizeof *next);
    drag_air.count=count;
}

static int stick_speed(int value){
    int d=value-128;
    if(d>30)return (d-30)*2;
    if(d< -30)return (d+30)*2;
    return 0;
}

static void air_stick(int ly,int rx,int ry){
    stick_roll=stick_pitch=0;
    if(!config.stick || editing || !car_in_air())return;
    stick_roll=-stick_speed(rx);
    stick_pitch=stick_speed(ry);
    if(!stick_pitch)stick_pitch=stick_speed(ly);
    /* A deliberate stick input takes over coasting on that axis. */
    if(!drag_air.tracking){
        if(stick_roll || stick_pitch)drag_air.caught=0;
        if(stick_roll)drag_air.roll=0;
        if(stick_pitch)drag_air.pitch=0;
    }
}

/* Return a mask so the digital controls still work on unused axes. */
unsigned vita_air_step(int32_t *pitch,int32_t *roll){
    int dx=drag_air.pending_roll,dy=drag_air.pending_pitch;
    drag_air.pending_roll=drag_air.pending_pitch=0;
    if(drag_air.tracking){
        *roll+=dx;
        *pitch+=dy;
        return 3;
    }
    /* Short swipes may start and end between physics ticks. Apply their
       displacement once, then continue on the next tick with release speed. */
    if(dx || dy){
        *roll+=dx;
        *pitch+=dy;
        return (dx?1u:0u)|(dy?2u:0u);
    }
    int x=drag_air.roll?drag_air.roll:stick_roll;
    int y=drag_air.pitch?drag_air.pitch:stick_pitch;
    unsigned mask=(x?1u:0u)|(y?2u:0u);
    if(drag_air.caught){
        mask=3;
        if(!drag_air.count)drag_air.caught=0;
        x=y=0;
    }
    *roll+=x;
    *pitch+=y;
    if(!drag_air.tracking){
        drag_air.roll=coast(drag_air.roll);
        drag_air.pitch=coast(drag_air.pitch);
    }
    return mask;
}
