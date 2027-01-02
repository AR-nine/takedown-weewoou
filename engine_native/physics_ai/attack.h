#pragma once
#include "core/engine.h"

/* sub_00197430 0x00197470..0x0019752C. The caller must supply real
   per-pair contact history. This preselection does not award a takedown. */
typedef struct {
    V source,other;                   /* vehicle +40 */
    float duration,minimum;           /* +528[i], global 003F740C */
    int sourceIndex,otherOwner;       /* signed +19BC, +1684 */
    unsigned mode;                    /* other +134C */
    uint8_t eventFlag,excluded;       /* +5B8, other->1198->18FA */
} AttackPair;
static inline bool attack_candidate(AttackPair p){
    if(!(p.duration>p.minimum)&&(!p.eventFlag||p.sourceIndex!=p.otherOwner))return false;
    float x=p.other.x-p.source.x,y=p.other.y-p.source.y,z=p.other.z-p.source.z;
    return x*x+y*y+z*z<25600.f&&p.mode!=3&&!p.excluded; /* 003B1944 */
}

/* sub_00194A80, 00194C37 and 00194C61..00194C88, ordinary contact. */
static inline float contact_time(float duration,float last,float now,float wait,float dt,bool hit){
    if(hit)return duration+dt;
    if(duration>0.f&&now>last+wait)return 0.f;
    return duration;
}

/* sub_00197430, 00197504..00197529. +15A8 is a clock, not points. */
static inline bool record_attack(struct AttackRecord *slot,AttackPair p,float clock){
    if(!attack_candidate(p))return false;
    *slot=(struct AttackRecord){clock,0,p.eventFlag};
    return true;
}

/* sub_001989A0, 00198ABF..00198B1A. The flag at esp+12 is not a
   collision classifier. It is only evaluated after a Slam was identified. */
static inline bool slam_flag(bool blocked,float previous,float now,float speed){
    return blocked||previous+3.f>now||70.f>speed*2.236936330795288f;
}

/* sub_001989A0: 00198B63..00198B81. Requires the type returned by
   sub_00197F90. A candidate alone does not supply a type. */
static inline bool slam_points(const struct SlamTable *t,unsigned type,bool superSlam,
                               bool burning,uint32_t *points){
    if(!t->valid||type>=4)return false;
    *points=t->types[superSlam][type]+(burning?t->burning:0);
    return true;
}

/* sub_00197F90, return value only. No sub_00141700 feedback side effect.
   Inputs are the +204 body transforms, not the contact impulse. */
typedef struct { V right,forward,pos; } AttackFrame;
static inline float attack_dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline V attack_unit(V v){
    float k=1.f/sqrtf(attack_dot(v,v));
    return (V){v.x*k,v.y*k,v.z*k};
}
static inline float attack_degrees(float dot){
    float r=(float)atan2((double)dot,(double)sqrtf(1.f-dot*dot));
    return (1.5707963705062866f-r)*57.295780181884766f;
}
/* sub_000FF160 -> sub_000FF0E0. */
static inline float attack_angle(V a,V b){
    float d=attack_dot(attack_unit(a),attack_unit(b));
    d=d>-1.f?d:-1.f;
    return attack_degrees(d<1.f?d:1.f);
}
static inline unsigned attack_type(AttackFrame a,AttackFrame b){
    V d={a.pos.x-b.pos.x,a.pos.y-b.pos.y,a.pos.z-b.pos.z};
    float angle=attack_angle(b.forward,a.forward);
    if(angle<45.f)return attack_angle(d,b.forward)<30.f?1:0;
    if(!(angle<135.f))return 0;
    float cross=attack_dot(b.right,a.forward);
    float side=attack_degrees(cross);
    if(!(side<25.f||side>155.f))return 0;
    V delta={b.pos.x-a.pos.x,b.pos.y-a.pos.y,b.pos.z-a.pos.z};
    float lateral=attack_dot(attack_unit(delta),a.right);
    return !!signbit(lateral)==!!signbit(cross)?3:2;
}
