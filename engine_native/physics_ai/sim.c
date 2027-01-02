#include "core/engine.h"
#include "native/graphics/culling_ps.c"

static void transition(State *s,Mode m){
    s->age=0;s->mode=m;
    xr_telemetry_note("telemetry=native_state tick=%u mode=%u crashes=%u",s->tick,m,s->crashes);
}
static void grid(State *s){
    s->runTicks=s->crashes=0;
    memset(s->debris,0,sizeof s->debris);
    for(unsigned i=0;i<CAR_COUNT;i++){
        float start=s->course?lap()*.5f:0;
        s->cars[i]=(Car){.s=wrap(start+(i==0?0:i==1?-10:i==2?57:i==3?-22:35*(int)i)),
            .lane=i==0||i==2?0:i==1?-3:i%2?3:-3,
            .speed=i==0||(s->dual&&i==1)?18:i==2?10:i<5?25:13,.boost=.68f,.gear=1};
    }
    transition(s,RACE);
}
static void impact(State *s,Car *a,Car *b){
    a->invulnerable=150;a->speed*=.29f;a->damage=limit(a->damage+.24f,0,1);
    a->dx=-a->dx*.48f;
    if(b){b->speed+=7;b->dx=b->lane<0?-6:6;b->invulnerable=90;}
    s->crashes++;atomic_fetch_add(&hitSerial,1);
    for(unsigned i=0;i<40;i++){
        float f=i*2.39996f;
        s->debris[i]=(Debris){a->s,a->lane,.72f,8*sinf(f),3+i%7,9*cosf(f),1.6f};
    }
    transition(s,IMPACT);
}
static void drive(Car *a,Pad p,float dt){
    bool boost=p.boost&&a->boost>0;
    float v=a->speed;
    a->gear=1+(int)limit(v/12,0,5);
    float engine=14-a->gear*1.15f;
    float drag=.0041f*v*v+1.15f;
    a->slip+=(p.brake*p.x-a->slip)*dt*6;
    a->boost=limit(a->boost+dt*(boost?-.28f:.018f+.2f*fabsf(a->slip)),0,1);
    a->speed=limit(v+dt*(p.gas*engine+(boost?23:0)-p.brake*22-drag),0,77);
    float turn=p.x*(v*.24f+1);
    a->dx+=(turn-a->dx)*dt*(7-4*fabsf(a->slip));
    a->lane+=dt*a->dx;
    a->roll+=dt*8*(.018f*a->dx-a->roll);
    a->s=wrap(a->s+dt*a->speed);
    a->spin=remainderf(a->spin+dt*v/.32f,2*PI);
    float road=.013f*sinf(a->s*.87f);
    a->spring+=dt*(130*(road-a->ride)-13*a->spring);
    a->ride+=a->spring*dt;
    if(a->invulnerable)a->invulnerable--;
}
void advance(State *s,Pad p[2]){
    s->tick++;s->age++;s->reverse=p[0].look;
    atomic_store(&rpm,s->mode==RACE?1000+(unsigned)(80*s->cars[0].speed):0);
    switch(s->mode){
    case INTRO:if(s->age>=480||p[0].accept||p[0].pause)transition(s,MENU);return;
    case MENU:
        if(p[0].change)s->crashMode=!s->crashMode;
        if(p[1].pause&&p[1].ok)s->dual=!s->dual;
        if(p[0].accept||p[0].pause)transition(s,GARAGE);
        return;
    case GARAGE:
        if(p[0].change)s->playerModel^=1;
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
        d->y-=13*dt;d->height+=d->y*dt;
        if(d->height<0){d->height=0;d->y*=-.5f;}
    }
    for(unsigned i=0;i<CAR_COUNT;i++){
        Car *a=s->cars+i;
        bool human=i==0||(i==1&&s->dual);
        Pad control={0};
        if(human)control=p[i];
        else{
            float target=i==2?10:i<5?36:16+i%6;
            float lane=i==2?0:i%2?3:-3;
            if(i!=2&&i<5&&fabsf(gap(a->s,s->cars[0].s))<11)lane=s->cars[0].lane;
            control.gas=limit((target-a->speed)*.5f+.25f,0,1);
            control.x=limit(.45f*(lane-a->lane)-.13f*a->dx,-1,1);
        }
        drive(a,control,dt);
        if(fabsf(a->lane)>7.1f){
            a->lane=copysignf(7.1f,a->lane);
            if(human&&!a->invulnerable&&s->mode==RACE&&a->speed>13)impact(s,a,NULL);
            else a->dx*=-.4f;
        }
    }
    if(s->mode!=RACE)return;
    for(unsigned i=0;i<(s->dual?2u:1u);i++)for(unsigned j=0;j<CAR_COUNT;j++){
        Car *a=s->cars+i,*b=s->cars+j;
        if(j==i||a->invulnerable||b->invulnerable||fabsf(gap(a->s,b->s))>5)continue;
        Node f=sample(a->s,a->lane),g=sample(b->s,b->lane);float dz,dx;
        td_cone(g.center.x-f.center.x,g.center.z-f.center.z,f.x,f.z,&dz,&dx);
        if(fabsf(dx)<1.78f&&fabsf(dz)<4.1f&&fabsf(a->speed-b->speed)>4){
            impact(s,a,b);return;
        }
    }
}
