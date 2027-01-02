/* CPU2 owns the temporary draw scope. Only the quantized rear heading and
 * three coordinates are passed to the renderer; no guest pointer is queued. */
#include "../frame_pipeline.h"
#include <stdatomic.h>
#include <math.h>
#include "culling_ps.c"

static struct {
    _Atomic(CPUContext *) owner;
    float x,z,dx,dz;
} rear_walk;
static atomic_uint rear_heading, rear_xyz[3];
static atomic_bool rear_repeat;

bool hal_xr_rear_enabled(void) {
#if defined(TD_DRC_REAR) || defined(TD_SYNTHETIC)
    return true;
#else
    return false;
#endif
}

static bool td_coordinate(const uint8_t *p,float *out) {
    unsigned bits=xr_ram_scalar_read(p,4);
    if((bits&0x7fffffffu)>0x49800000u)return false;
    memcpy(out,&bits,4);
    return true;
}

void td_rear_end(CPUContext *cpu) {
    if(atomic_load_explicit(&rear_walk.owner,memory_order_relaxed)==cpu)
        atomic_store_explicit(&rear_walk.owner,NULL,memory_order_release);
}

void td_rear_pose(CPUContext *cpu) {
    /* Only the race pass calls this entry. An interrupted walk or a
     * missing pose must re-prime the auxiliary camera on the next pass. */
    static bool next_repeat;
    bool repeat=next_repeat;
    next_repeat=false;
    td_rear_end(cpu);
    atomic_store_explicit(&rear_repeat,false,memory_order_relaxed);
    atomic_store_explicit(&rear_heading,0,memory_order_release);
    if(!hal_xr_rear_enabled())return;
    XrMemory *ram=cpu->thread->memory;
    const uint8_t *race=xr_ram_read_span(ram,TD_RACE_ENABLED,1);
    const uint8_t *world=xr_ram_read_span(ram,TD_WORLD_READY,1);
    if(!race || !*race || !world || !*world)return;
    const uint8_t *p=xr_ram_read_span(ram,TD_PLAYER_SLOT,4);
    unsigned car=p?xr_ram_scalar_read(p,4):0;
    if(car<4096 || car>UINT32_MAX-TD_CAR_MATRIX-4)return;
    p=xr_ram_read_span(ram,car+TD_CAR_MATRIX,4);
    unsigned matrix=p?xr_ram_scalar_read(p,4):0;
    if(matrix<4096 || matrix>UINT32_MAX-64)return;
    p=xr_ram_read_span(ram,matrix,64);
    float x,z,pos[3];
    if(!p || !td_coordinate(p+TD_MATRIX_FORWARD,&x) ||
       !td_coordinate(p+TD_MATRIX_FORWARD+8,&z))return;
    for(unsigned k=0;k<3;k++)if(!td_coordinate(p+48+4*k,&pos[k]))return;
    float length=x*x+z*z;
    if(length<=0.0001f || length>=4.f)return;
    float s=-1.f/sqrtf(length);
    rear_walk.x=pos[0];rear_walk.z=pos[2];
    rear_walk.dx=x*s;rear_walk.dz=z*s;
    unsigned packed=((uint32_t)(uint16_t)(int)(x*(32767.f*s))<<16)|
                      (uint16_t)(int)(z*(32767.f*s));
    for(unsigned k=0;k<3;k++){
        unsigned bits;memcpy(&bits,&pos[k],4);
        atomic_store_explicit(&rear_xyz[k],bits,memory_order_relaxed);
    }
    if(!repeat)atomic_store_explicit(&rear_walk.owner,cpu,memory_order_release);
    next_repeat=!repeat;
    atomic_store_explicit(&rear_repeat,repeat,memory_order_relaxed);
    atomic_store_explicit(&rear_heading,packed,memory_order_release);
}

bool hal_xr_rear_repeat(void) {
    return atomic_load_explicit(&rear_repeat,memory_order_relaxed);
}

uint32_t hal_xr_rear_heading(void) {
    return atomic_exchange_explicit(&rear_heading,0,memory_order_acquire);
}

void hal_xr_rear_position(float dst[3]) {
    for(unsigned k=0;k<3;k++) {
        unsigned bits=atomic_load_explicit(&rear_xyz[k],memory_order_relaxed);
        memcpy(dst+k,&bits,4);
    }
}

/* Consult only after a front rejection. The four broad-phase vertices have
 * the same XZ footprint as their upper corners. The eight fine-phase
 * vertices can cross the cone without any corner being inside it.
 * Reject a sector only if all vertices fail one separating plane.
 * Vehicle centres use a strict 100-unit radial limit in the Y-up world. */
bool td_rear_include(CPUContext *cpu,unsigned va,unsigned corners) {
    if(atomic_load_explicit(&rear_walk.owner,memory_order_acquire)!=cpu ||
       (corners!=1 && corners!=4 && corners!=8) || va<4096)return false;
    if(corners==4) {
        if(va>UINT32_MAX-16)return false;
        va+=16;
    }
    if(va>UINT32_MAX-16*corners)return false;
    const uint8_t *p=xr_ram_read_span(cpu->thread->memory,va,16*corners);
    if(!p)return false;
    unsigned mask=0;
    for(unsigned i=0;i<corners;i++,p+=16) {
        float x,z;
        if(!td_coordinate(p,&x) || !td_coordinate(p+8,&z))return false;
        /* No separating plane remains. Keep validating guest coordinates
         * but avoid extra paired projection and mask work. */
        if(mask==63)continue;
        x-=rear_walk.x;z-=rear_walk.z;
        float depth,side;
        td_cone(x,z,rear_walk.dx,rear_walk.dz,&depth,&side);
        const float width=1.7320508f*depth;
        if(corners==1)
            return depth>0.f && x*x+z*z<=10000.f && side>=-width && side<=width;
        mask|=(depth>0.f) | ((depth<=100.f)<<1) | ((side>=-width)<<2) |
              ((side<=width)<<3) | ((side<=100.f)<<4) | ((side>=-100.f)<<5);
    }
    return mask==63;
}
