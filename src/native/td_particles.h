#pragma once
#include <stdint.h>
#include <string.h>

uint8_t *td_points_begin(CPUContext *,uint32_t);
uint32_t td_points_end(uint8_t *,uint32_t,uint32_t,unsigned);

/* Four LE birth times precede four position/velocity pairs. A particle is
 * expired at exactly now-life and is still unborn at exactly now.
 * Unordered comparisons must retain the ordinary simulator path. */
static inline float td_particle_float(const uint8_t *p) {
    uint32_t bits;
    float f;
    memcpy(&bits,p,sizeof bits);
    bits=__builtin_bswap32(bits);
    memcpy(&f,&bits,sizeof f);
    return f;
}

static inline unsigned td_inactive_groups(const uint8_t *groups,unsigned limit,
                                         float now,float cutoff) {
    for (unsigned i=0;i<limit;i++) {
        const uint8_t *times=groups+144*i;
        if(i+3<limit)__builtin_prefetch(times+432,0,1);
        unsigned inactive=1;
#pragma GCC unroll 4
        for (unsigned j=0;j<4;j++) {
            float birth=td_particle_float(times+4*j);
            inactive &= (birth>=now) | (cutoff>=birth);
        }
        if (!inactive) return i;
    }
    return limit;
}

typedef struct {
    const uint8_t *groups;
    uint32_t first;
    float now,cutoff;
} TdParticleRange;

/* Validate the emitter once after the graphics reserve callback. Only
 * plain RAM disjoint from the guest stack and command destination can
 * skip scratch writes. No mapping survives a subsequent callback. */
static inline TdParticleRange td_particle_range(CPUContext *cpu,uint32_t emitter,
                                               uint32_t stack,uint32_t cursor) {
    const TdParticleRange slow={0};
    XrMemory *memory=cpu->thread->memory;
    enum { emitter_size=0xe114, stack_size=0xa0, reserve=0x1908*4 };
    if ((emitter|stack|cursor)&3u || emitter<4096 || stack<4096 ||
        emitter>XR_KERNEL_DATA_BASE-emitter_size ||
        stack>XR_KERNEL_DATA_BASE-stack_size ||
        !xr_memory_access(memory,emitter,emitter_size,XR_ACCESS_READ) ||
        !xr_memory_access(memory,stack,stack_size,XR_ACCESS_READ|XR_ACCESS_WRITE))
        return slow;
    const uint8_t *ram=memory->ram;
    const uint8_t *out=xr_ram_scalar_ptr(memory,cursor,4,XR_ACCESS_WRITE);
    if (!out || out>ram+XR_KERNEL_DATA_BASE-reserve) return slow;
    unsigned dst=(unsigned)(out-ram);
    uint32_t config=(uint32_t)xr_ram_scalar_read(ram+emitter+0xe110,4);
    if ((config&3u) || config<4096 || config>XR_KERNEL_DATA_BASE-16 ||
        !xr_memory_access(memory,config+12,4,XR_ACCESS_READ)) return slow;
    if ((emitter<stack+stack_size && stack<emitter+emitter_size) ||
        (config+12<stack+stack_size && stack<config+16) ||
        (emitter<dst+reserve && dst<emitter+emitter_size) ||
        (config+12<dst+reserve && dst<config+16) ||
        (stack<dst+reserve && dst<stack+stack_size)) return slow;
    float now=td_particle_float(ram+stack+0x3c);
    float life=td_particle_float(ram+config+12);
    return (TdParticleRange){ram+emitter+16,emitter+16,now,now-life};
}

static inline unsigned td_skip_particles(const TdParticleRange *range,
                                         uint32_t group,unsigned left) {
    /* Each of the four batches has 100 quartets. Leave the final quartet
     * to rebuild the same live XMM lanes and stack values on return. */
    unsigned off=group-range->first;
    if (!range->groups || left<=1 || left>100 || off>144u*(400-left)) return 0;
    return td_inactive_groups(range->groups+off,left-1,range->now,range->cutoff);
}
