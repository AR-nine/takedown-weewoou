/* Only this port knows the device layout and the game draw ABI.
 * Consume material changes before reserving space. Preserve CPU1's order
 * relative to textures, clears, resolves and every non-mesh operation. */
#define RECOMP_GENERATED_CODE
#define XR_RECOMP_CACHED_CONTEXT 1
#include "recomp_types.h"
#include "xr_indexed_draw.h"

/* The two RenderWare callbacks call the device directly after a
 * 001D7040 material flush. The engine passes use the 001D7D10 wrapper. */
static bool atomic_callback(unsigned caller) {
    return caller==0x001e66ffu || caller==0x001f55e9u;
}

bool td_renderer_entry(unsigned caller,unsigned pass) {
    if(caller!=0x001d7d29u)return atomic_callback(caller);
    switch(pass) {
    /* 00031AB0, both car strip passes, and indexed atomics. */
    case 0x00031d19: case 0x00031e00:
    case 0x0003b02e: case 0x001ebe1f:
        return true;
    /* World sectors and reflection visibility. */
    case 0x001ad0e7: case 0x001ad1e2: case 0x001ad324:
    case 0x001ad43d: case 0x001ad5bb: case 0x001ad68e:
    case 0x0003aab1:
        return true;
    default:
        return false;
    }
}

/* Only the compact horizontal direction crosses into presentation. */
#include <stdatomic.h>
#include <math.h>
static atomic_uint rear_heading;
void td_rear_pose(CPUContext *cpu){
#if defined(TD_DRC_REAR) || defined(TD_SYNTHETIC)
    XrMemory *ram=cpu->thread->memory;
    const uint8_t *p=xr_ram_read_span(ram,0x64b38c,4);
    uint32_t car=p?xr_ram_scalar_read(p,4):0;
    p=car>=4096&&car<=UINT32_MAX-0x208?xr_ram_read_span(ram,car+0x204,4):NULL;
    uint32_t matrix=p?xr_ram_scalar_read(p,4):0;
    p=matrix>=4096&&matrix<=UINT32_MAX-0x30?xr_ram_read_span(ram,matrix+32,12):NULL;
    unsigned packed=0;
    if(p){
        uint32_t a=xr_ram_scalar_read(p,4),b=xr_ram_scalar_read(p+8,4);
        float x,z;memcpy(&x,&a,4);memcpy(&z,&b,4);
        float length=x*x+z*z;
        if(length>0.0001f&&length<4.f){
            float s=-32767.f/sqrtf(length);
            packed=((uint32_t)(uint16_t)(int)(x*s)<<16)|(uint16_t)(int)(z*s);
        }
    }
    atomic_store_explicit(&rear_heading,packed,memory_order_release);
#else
    (void)cpu;
#endif
}
uint32_t hal_xr_rear_heading(void){
    return atomic_exchange_explicit(&rear_heading,0,memory_order_acquire);
}

/* Keep the GamePad useful before the first complete reflection pass. */
bool hal_xr_aux_mirror(void){return true;}

#ifndef TD_SYNTHETIC
extern void sub_001D7040(void);
extern void sub_00350000(void);
extern bool td_indexed_ready(CPUContext *);
bool xr_port_native_draws(void) {return true;}

/* Enter from the native sector walk or a legacy caller. Keep the
 * synthetic stack shape so the device fallback can inspect its caller. */
void td_renderer_mesh(void) {
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,0x001d7d15u);
    RECOMP_ABI_CALL(0x001d7040u,sub_001D7040);
    g_eax=MEM_READ32(g_esp+12);
    g_ecx=MEM_READ32(g_esp+8);
    g_edx=MEM_READ32(g_esp+4);
    PUSH32(g_esp,g_eax);
    PUSH32(g_esp,g_ecx);
    PUSH32(g_esp,g_edx);
    /* A prepared sector bypasses the entire D3D entry. Dirty streams,
     * fences and DMA refill still require the guest device callbacks. */
    PUSH32(g_esp,0x001d7d29u);
    if(!td_indexed_ready(_xr_cpu)) {
        RECOMP_ABI_CALL(0x00350000u,sub_00350000);
    }
    g_esp+=4;
}
void sub_001D7D10(void) { td_renderer_mesh(); }
#endif

/* Source, destination and saved registers have passed the alias checks
 * in td_indexed. A display list can be read or patched later by the guest
 * and must remain in the original encoding. */
bool td_renderer_submit(uint8_t *dst,const uint8_t *indices,unsigned count,
                        unsigned prim,unsigned bytes,unsigned caller,unsigned flags) {
    if((caller!=0x001d7d29u && !atomic_callback(caller)) || (flags&0x804)!=0x800)return false;
    if(count<3||count>XR_INDEX_LIMIT||bytes<12+2*count||bytes%4)return false;
    unsigned meta=xr_mesh_meta(bytes/4-1,prim,count);
    xr_ram_scalar_write(dst,4,XR_NATIVE_MESH_TAG);
    xr_ram_scalar_write(dst+4,4,meta);
    memcpy(dst+8,indices,count*2);
    memset(dst+8+count*2,0,bytes-12-count*2);
    xr_ram_scalar_write(dst+bytes-4,4,~meta);
    return true;
}
