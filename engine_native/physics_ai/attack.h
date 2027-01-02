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
