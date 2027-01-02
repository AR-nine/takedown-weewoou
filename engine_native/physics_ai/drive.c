#include "core/engine.h"

/* Indices follow the registration sequence in values.inc. */
enum { MASS=0, TURN_HEIGHT=11, DRAG=17, ACCEL=20, BRAKES, COAST, BOOST_MPH,
       TORQUE=26, PEAK, FALL, IDLE, MAXIMUM, DOWN, UP, FIRST=35, FINAL=41,
       KICK, DURATION, ANGLE_MIN, ANGLE_MAX, V_MIN, V_MAX, RESPONSE,
       STEER_DRAG, SLIDE_MAX, SLIDE_MIN, DRIFT_SPEED=56 };
#define RADIANS .10471975803375244f
#define MPH 2.236936330795288f /* float at 0x0038994C */
/* Deterministic part of sub_00121560. Engine speeds are rad/s. */
static float torque_factor(float omega,float peak,float fall,float maximum){
    if(omega<peak)return (omega/peak+1)*.5f;
    if(omega<=fall)return 1;
    return (maximum-omega)/(maximum-fall)*.25f+.75f;
}
/* sub_00121560, 0x00121912..0x0012193D. ESI+54 is engine speed. */
static float engine_slew(float previous,float target,float up,float down){
    if(target>previous+up)return previous+up;
    if(previous-down>target)return previous-down;
    return target;
}
/* sub_00121560, 0x00121A69..0x00121AEA. Vehicle +BC, +13D4,
   +13F4 -> +10DC/+11C0/+11F1. The prototype has only timed boost. */
static float boost_factor(float factor,bool enabled,float speed,float mph_limit,
                          float now,float start,bool instant,float kick,float duration){
    if(!enabled||!(mph_limit>speed*MPH))return factor;
    if(instant)return kick+1.f;
    float elapsed=now-start;
    if(!(duration>elapsed))return factor;
    return (1.f-elapsed/duration)*kick+1.f;
}
/* sub_00121560, 0x00121AEA..0x00121B07. Unsigned wrap, signed SAR. */
static uint32_t torque_seed(unsigned seed[2]){
    uint32_t x=seed[0],y=seed[1];
    x=(x<<16)+(uint32_t)((int32_t)x>>16)+y;
    seed[0]=x;seed[1]=x+y;
    return x;
}
static float transmission(Car *c,const Vehicle *car,float gas,float dt,bool boost){
    const float *v=car->tune.v;
    float final=v[FINAL],input=c->speed/car->radius;
    float target=final*v[FIRST+c->gear-1]*input;
    float down=v[DOWN]*RADIANS,up=v[UP]*RADIANS;
    float max=v[MAXIMUM]*RADIANS*(boost?1.1f:1.f);
    if(c->shift>0)c->shift-=dt;
    else{
        c->upHold-=dt;c->downHold-=dt;
        if(c->gear>1&&c->downHold<=0&&((target<down&&gas<.5f)||target<.75f*down)){
            --c->gear;c->shift=.35f;c->upHold=1;
        }else if(target>up&&c->gear<(int)car->tune.gears&&c->upHold<=0){
            ++c->gear;c->shift=boost?.10f:.35f;c->downHold=boost?.10f:1;
        }
    }
    c->omega=engine_slew(c->omega,target,boost?45:15,8);
    c->omega=limit(c->omega,v[IDLE]*RADIANS,max);
    float factor=torque_factor(c->omega,v[PEAK]*RADIANS,v[FALL]*RADIANS,max);
    factor=boost_factor(factor,boost,c->speed,v[BOOST_MPH],v[DURATION],c->kick,
                        false,v[KICK],v[DURATION]);
    uint32_t x=torque_seed(c->seed);
    /* 0x00121B20 and 0x00121B26 load binary32 constants before x87 arithmetic. */
    double jitter=(double).95f+(double).1f*((double)x/4294967296.);
    return (float)(jitter*v[FIRST+c->gear-1]*final*v[TORQUE]*factor*gas);
}

/* sub_0011ECF0 0x0011F26A..0x0011F309 and 0x0011F33B..0x0011F36A.
   Ordinary steering branch, no forced lock. sub_00134710 copies the five
   tuning fields to vehicle +1378..1388. Input +1408, history +1424.
   Keep signed output +1164 in degrees until the local renderer boundary. */
static float steering_deg(const float *v,float speed,float request,float *history){
    float angle=v[V_MAX]-(speed-v[V_MIN])*1.4f; /* 0x003925A4 */
    if(v[ANGLE_MIN]>angle)angle=v[ANGLE_MIN];
    if(angle>v[ANGLE_MAX])angle=v[ANGLE_MAX];
    float delta=request-*history;
    if(request>*history){
        if(delta>v[RESPONSE])request=*history+v[RESPONSE];
    }else if(0.f-v[RESPONSE]>delta)request=*history-v[RESPONSE];
    *history=request;
    return 0.f-request*angle;
}

/* sub_0011ECF0 0x0011F593..0x0011F638. Inputs at ESP+10 (absolute
   direction dot product), EBX+13D0, XMM1, EBX+1404 and EBX+1414.
   Requires the original drift state and body orientation. Keep isolated
   until those inputs are available. */
static inline float slide_target(const float *v,float dot_abs,float scale,float input,
                                 float pedal,float pressure){
    float slide=(input-dot_abs/scale)*(v[SLIDE_MAX]-v[SLIDE_MIN]);
    slide+=v[SLIDE_MIN];
    slide+=pedal;
    if(pressure>.5f)slide-=pressure-.5f;
    if(v[SLIDE_MIN]>slide)slide=v[SLIDE_MIN];
    if(slide>v[SLIDE_MAX])slide=v[SLIDE_MAX];
    return slide;
}

/* sub_00124080 0x00124288..0x001242B4, after the transform call.
   ESP+0xA4 is extension relative to rest, +0x88 is contact speed.
   See sub_00134710 at 0x0013471C for the two axle parameter sets. */
static inline float strut_force(float extension,float speed,float stiffness,float damping){
    return (0.f-extension*stiffness)+speed*damping;
}

/* Integrate each spring against the local road. Use axle distances to
   distribute supported mass, keeping compression relative to static sag. */
static void suspension(Car *a,const Vehicle *car,float dt){
    const float *v=car->tune.v;
    Node n=sample(a->s,a->lane);
    float front=fabsf(car->mount[0].z),rear=fabsf(car->mount[2].z);
    float wheelbase=front+rear;
    float displacement[4];
    for(unsigned i=0;i<4;i++){
        V m=car->mount[i];
        V p={n.center.x+m.x*n.z+m.z*n.x,n.center.y,n.center.z-m.x*n.x+m.z*n.z};
        float y=sample(a->s+m.z,a->lane+m.x).center.y;
        displacement[i]=ground(p,y)-n.center.y;
    }
    /* Independent left/right wheel impulses, one paired operation per axle. */
    for(unsigned i=0;i<4;i+=2){
        unsigned k=i?5:1;
        float mass=.5f*v[MASS]*(i?front:rear)/wheelbase;
        float denom=mass+dt*v[k+3],step=dt*v[k+2];
        float l=limit(displacement[i]-a->travel[i],-v[k+1],v[k+1]);
        float r=limit(displacement[i+1]-a->travel[i+1],-v[k+1],v[k+1]);
#ifdef ESPRESSO
        float pair,tmp;
        __asm__(".machine push\n\t.machine gekko\n\t"
                "ps_merge00 %0,%2,%3\n\tps_merge00 %1,%4,%5\n\t"
                "ps_muls0 %0,%0,%6\n\tps_muls0 %1,%1,%7\n\t"
                "ps_add %0,%0,%1\n\tps_merge11 %1,%0,%0\n\t.machine pop"
                : "=&f"(pair),"=&f"(tmp)
                : "f"(l),"f"(r),"f"(a->vertical[i]),"f"(a->vertical[i+1]),"f"(step),"f"(mass));
        a->vertical[i]=pair/denom;a->vertical[i+1]=tmp/denom;
#else
        a->vertical[i]=(mass*a->vertical[i]+step*l)/denom;
        a->vertical[i+1]=(mass*a->vertical[i+1]+step*r)/denom;
#endif
        a->travel[i]+=a->vertical[i]*dt;
        a->travel[i+1]+=a->vertical[i+1]*dt;
    }
    float *z=a->travel;
    a->ride=(z[0]+z[1]+z[2]+z[3])*.25f;
    a->pitch=atan2f((z[2]+z[3]-z[0]-z[1])*.5f,wheelbase);
    float track=fabsf(car->mount[0].x-car->mount[1].x);
    a->roll=atan2f((z[0]+z[2]-z[1]-z[3])*.5f,track);
}
void dynamics(Car *a,const Vehicle *car,Pad p,float dt,bool aftertouch,bool nearby){
    const float *v=car->tune.v;
    float speed=a->speed;
    bool boost=!aftertouch&&p.boost&&a->boost>0;
    if(boost&&!a->boosting)a->kick=v[DURATION];
    a->boosting=boost;
    a->kick=fmaxf(0,a->kick-dt);
    if(car->tune.gears){
        float gas=aftertouch?0:boost?fmaxf(.9f,p.gas):p.gas;
        float torque=transmission(a,car,gas,dt,boost);
        float brake=p.brake*v[BRAKES]*9.81f;
        float force=torque/car->radius-v[DRAG]*speed*speed-v[MASS]*brake;
        if(gas==0&&!aftertouch)force+=v[COAST];
        float cap=boost?v[BOOST_MPH]/MPH:v[MAXIMUM]*RADIANS*car->radius/(v[FINAL]*v[FIRST+car->tune.gears-1]);
        a->speed=limit(speed+dt*fminf(force/v[MASS],v[ACCEL]*9.81f),0,fmaxf(cap,speed-dt*9.81f));
        /* The scene loader mirrors X, so invert the signed wheel angle. */
        a->steer=-steering_deg(v,speed,p.x,&a->stick)*(PI/180);
        bool drift=p.brake>0&&speed*MPH>=v[DRIFT_SPEED];
        a->slip+=(limit(drift?fabsf(p.x)*v[SLIDE_MAX]:0,0,1)-a->slip)*limit(dt/v[RESPONSE],0,1);
        a->dx+=(speed*sinf(a->steer)-a->dx)*limit(dt*(1-a->slip)/v[RESPONSE],0,1);
        a->boost=limit(a->boost+dt*(boost?-1/fmaxf(dt,v[DURATION]):a->slip),0,1);
    }else{
        /* Traffic records only contain mass and spring data. */
        a->speed+=dt*p.gas;
        a->dx=p.x;
    }
    a->lane+=dt*a->dx;
    a->s=wrap(a->s+dt*a->speed);
    a->spin=remainderf(a->spin+dt*speed/car->radius,2*PI);
    if(nearby)suspension(a,car,dt);
    if(a->invulnerable)a->invulnerable--;
}
