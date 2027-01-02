#include "core/engine.h"


static void transition(State *s,Mode m){
    s->age=0;s->mode=m;
    atomic_store(&musicHeld,m==IMPACT||m==PAUSE);
    xr_telemetry_note("telemetry=native_state tick=%u mode=%u crashes=%u",s->tick,m,s->crashes);
}
static void grid(State *s){
    s->runTicks=s->crashes=0;
    memset(s->debris,0,sizeof s->debris);
    for(unsigned i=0;i<CAR_COUNT;i++){
        float start=lap()*(s->course?.16f:.477f);
        s->cars[i]=(Car){.s=wrap(start+(i==0?0:i==1?-10:i==2?57:i==3?-22:35*(int)i)),
            .lane=i==0||i==2?0:i==1?-3:i%2?3:-3,
            .speed=i==0||(s->dual&&i==1)?18:i==2?10:i<5?25:13,.boost=.68f,.gear=1,.seed={i+1,s->tick}};
    }
    transition(s,RACE);
}
static void impact(State *s,unsigned i,unsigned j,float wall){
    Car *a=s->cars+i,*b=j<CAR_COUNT?s->cars+j:NULL;
    const Vehicle *v=assets.fleet+vehicle_id(s,i);
    float mass=v->tune.v[0],other=b?assets.fleet[vehicle_id(s,j)].tune.v[0]:0;
    float dx=b?b->lane-a->lane:wall,dz=b?gap(b->s,a->s):0;
    float distance=hypotf(dx,dz);
    if(distance<.001f)return;
    dx/=distance;dz/=distance;
    float closing=(a->dx-(b?b->dx:0))*dx+(a->speed-(b?b->speed:0))*dz;
    if(closing<=0)return;
    /* Inelastic normal impulse. Contact labels describe direction only. */
    float impulse=closing/(1/mass+(b?1/other:0));
    a->speed=fmaxf(0,a->speed-dz*impulse/mass);
    a->dx-=dx*impulse/mass;
    if(b){
        b->speed=fmaxf(0,b->speed+dz*impulse/other);
        b->dx+=dx*impulse/other;
    }
    if(closing<4)return;
    a->invulnerable=150;
    a->damage=limit(a->damage+impulse/(mass*v->tune.v[46]),0,1);
    a->crushX=dx;a->crushZ=dz;
    if(b){
        b->invulnerable=90;
        b->damage=limit(b->damage+impulse/(other*v->tune.v[46]),0,1);
        b->crushX=-dx;b->crushZ=-dz;
    }
    s->struck=i;
    s->crashes++;atomic_fetch_add(&hitSerial,1);
    xr_telemetry_note("telemetry=native_contact kind=%s model=%u other=%u closing_cm=%u impulse=%u weights=%u",
        !b?"wall":fabsf(dx)>fabsf(dz)?"side":"longitudinal",vehicle_id(s,i),j,
        (unsigned)(100*closing),(unsigned)impulse,v->weighted);
    for(unsigned k=0;k<40;k++){
        V point=v->hull.points[k%v->hull.count];
        float angle=k*2.39996f;
        s->debris[k]=(Debris){wrap(a->s+point.z),a->lane+point.x,point.y+v->radius,
            closing*sinf(angle),closing*fabsf(cosf(angle)),a->speed+closing*cosf(angle),1.6f};
    }
    transition(s,IMPACT);
}
void advance(State *s,Pad p[2]){
    s->tick++;s->age++;s->reverse=p[0].look;
    atomic_store(&rpm,s->mode==RACE?(unsigned)(s->cars[0].omega/.104719758f):0);
    switch(s->mode){
    case INTRO:if(s->age>=480||p[0].accept||p[0].pause)transition(s,MENU);return;
    case MENU:
        if(p[0].change)s->crashMode=!s->crashMode;
        if(p[1].pause&&p[1].ok)s->dual=!s->dual;
        if(p[0].accept||p[0].pause)transition(s,GARAGE);
        return;
    case GARAGE:
        if(p[0].change&&assets.playable)s->playerModel=(s->playerModel+1)%assets.playable;
        if(p[0].back)transition(s,MENU);else if(p[0].accept)transition(s,ROUTE);
        return;
    case ROUTE:
        if(p[0].change)s->course^=1;
        if(p[0].back)transition(s,GARAGE);else if(p[0].accept)grid(s);
        return;
    case PAUSE:
        if(p[0].back)transition(s,MENU);
        else if(p[0].accept||p[0].pause)transition(s,s->previous);
        return;
    case RESULTS:if(p[0].accept||p[0].pause)transition(s,MENU);return;
    default:break;
    }
    if(p[0].pause){s->previous=s->mode;transition(s,PAUSE);return;}
    if(s->mode==IMPACT&&s->age>110){
        transition(s,s->crashMode?RESULTS:RACE);return;
    }
    if(++s->runTicks>60*150){transition(s,RESULTS);return;}
    float dt=s->mode==IMPACT?DT*.22f:DT;
    for(unsigned j=0;j<40;j++){
        Debris *d=s->debris+j;
        if(d->life<=0)continue;
        d->life-=dt;d->s=wrap(d->s+d->z*dt);d->lane+=d->x*dt;
        d->y-=9.81f*dt;d->height+=d->y*dt;
        if(d->height<0){d->height=0;d->y*=-.5f;}
    }
    for(unsigned i=0;i<CAR_COUNT;i++){
        Car *a=s->cars+i;
        bool human=i==0||(i==1&&s->dual);
        Pad control={0};
        const Vehicle *v=assets.fleet+vehicle_id(s,i);
        Node road=sample(a->s,0);

        if(human)control=p[i];
        else{
            float target=i==2?10:i<5?36:16+i%6;
            float lane=i==2?0:copysignf(.5f*road.width,i%2?1:-1);
            if(i!=2&&i<5&&fabsf(gap(a->s,s->cars[0].s))<11)lane=s->cars[0].lane;
            control.gas=limit((target-a->speed)*.5f+.25f,0,1);
            control.x=limit(.45f*(lane-a->lane)-.13f*a->dx,-1,1);
            if(!v->tune.gears)control.gas=target-a->speed;
        }
        bool nearby=human||fabsf(gap(a->s,s->cars[0].s))<150||
            (s->dual&&fabsf(gap(a->s,s->cars[1].s))<150);
        dynamics(a,v,control,dt,s->mode==IMPACT&&i==s->struck,nearby);
        if(human&&s->mode==RACE)follow_step(a,dt);
#ifdef NATIVE_LAN
        if(!i&&s->capture&&s->mode==RACE&&
           (s->runTicks==190||s->runTicks==379))
            xr_telemetry_note("telemetry=native_vehicle tick=%u boost=%u slip_milli=%d wheel_hits=%u",
                s->runTicks,(unsigned)a->boosting,(int)(a->slip*1000),
                (unsigned)(a->wheel[0].hit+a->wheel[1].hit+a->wheel[2].hit+a->wheel[3].hit));
#endif
        float side=copysignf(1,a->lane);
        Node center=sample(a->s,0);
        float extent=v->hull.halfWidth;
        float bound=center.outer[side>0];
        if(nearby&&fabsf(a->lane)+extent>=center.width){
            bound=barrier(center,side,v->radius);
        }
        float space=fmaxf(0,bound-extent);
        if(fabsf(a->lane)>space){
            a->lane=space*side;
            if(human&&!a->invulnerable&&s->mode==RACE)impact(s,i,CAR_COUNT,side);
            if(a->dx*side>0)a->dx=0;
        }
    }
    if(s->mode!=RACE)return;
    for(unsigned i=0;i<CAR_COUNT;i++)for(unsigned j=i+1;j<CAR_COUNT;j++){
        Car *a=s->cars+i,*b=s->cars+j;
        if(a->invulnerable||b->invulnerable)continue;
        const Vehicle *v=assets.fleet+vehicle_id(s,i),*w=assets.fleet+vehicle_id(s,j);
        if(fabsf(gap(a->s,b->s))>v->hull.front+v->hull.back+w->hull.front+w->hull.back)continue;
        if(!contact(v,a,w,b))continue;
        if(i==0||(s->dual&&i==1)){
            impact(s,i,j,0);
            if(s->mode==IMPACT)return;
        }else{
            float m=v->tune.v[0],n=w->tune.v[0];
            a->speed=b->speed=(m*a->speed+n*b->speed)/(m+n);
        }
    }
}
