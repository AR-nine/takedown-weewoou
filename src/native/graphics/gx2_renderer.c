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
    case 0x000327f0: /* secondary rigid mesh in 32580 */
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

#include "td_rear_cull.h"

/* Keep the GamePad useful before the first usable vehicle pose. */
bool hal_xr_aux_mirror(void){return true;}

extern bool td_material_ready(CPUContext *);
/* Mirror the three RW arguments and the device return address with a
 * single page check. Preserve source registers for both the native
 * entry and the dirty-device fallback. Never straddle a guard page. */
bool td_renderer_args(CPUContext *cpu){
    CPUContext *_xr_cpu=cpu;
    unsigned sp=g_esp;
    if(sp<4112u||(sp&3u))return false;
    uint8_t *p=xr_vector_span(cpu,sp-16,32,XR_ACCESS_READ|XR_ACCESS_WRITE);
    if(!p)return false;
    g_eax=xr_ram_scalar_read(p+28,4);
    g_ecx=xr_ram_scalar_read(p+24,4);
    g_edx=xr_ram_scalar_read(p+20,4);
    memcpy(p+4,p+20,12);
    xr_ram_scalar_write(p,4,0x001d7d29u);
    g_esp=sp-16;
    return true;
}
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
    if(!td_material_ready(_xr_cpu))RECOMP_ABI_CALL(0x001d7040u,sub_001D7040);
    if(!td_renderer_args(_xr_cpu)){
        g_eax=MEM_READ32(g_esp+12);
        g_ecx=MEM_READ32(g_esp+8);
        g_edx=MEM_READ32(g_esp+4);
        PUSH32(g_esp,g_eax);
        PUSH32(g_esp,g_ecx);
        PUSH32(g_esp,g_edx);
        PUSH32(g_esp,0x001d7d29u);
    }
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
