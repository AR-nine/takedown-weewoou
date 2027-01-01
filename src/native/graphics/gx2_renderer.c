/* Only this port knows the device layout and the game draw ABI.
 * Consume material changes before reserving space. Preserve CPU1's order
 * relative to textures, clears, resolves and every non-mesh operation. */
#define RECOMP_GENERATED_CODE
#define XR_RECOMP_CACHED_CONTEXT 1
#include "recomp_types.h"
#include "xr_indexed_draw.h"

#ifndef TD_SYNTHETIC
extern void sub_001D7040(void);
extern void sub_00350000(void);
bool xr_port_native_draws(void) {return true;}

void sub_001D7D10(void) {
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,0x001d7d15u);
    RECOMP_ABI_CALL(0x001d7040u,sub_001D7040);
    g_eax=MEM_READ32(g_esp+12);
    g_ecx=MEM_READ32(g_esp+8);
    g_edx=MEM_READ32(g_esp+4);
    PUSH32(g_esp,g_eax);
    PUSH32(g_esp,g_ecx);
    PUSH32(g_esp,g_edx);
    /* Retain the device's reserve/refill and completion callbacks. The
     * native emitter below replaces the entire command writer between them. */
    PUSH32(g_esp,0x001d7d29u);
    RECOMP_ABI_CALL(0x00350000u,sub_00350000);
    g_esp+=4;
}
#endif

/* Source, destination and saved registers have passed the alias checks
 * in td_indexed. A display list can be read or patched later by the guest
 * and must remain in the original encoding. */
bool td_renderer_submit(uint8_t *dst,const uint8_t *indices,unsigned count,
                        unsigned prim,unsigned bytes,unsigned caller,unsigned flags) {
    if(caller!=0x001d7d29u || (flags&0x804)!=0x800)return false;
    if(count<3||count>XR_INDEX_LIMIT||bytes<12+2*count||bytes%4)return false;
    unsigned meta=xr_mesh_meta(bytes/4-1,prim,count);
    xr_ram_scalar_write(dst,4,XR_NATIVE_MESH_TAG);
    xr_ram_scalar_write(dst+4,4,meta);
    memcpy(dst+8,indices,count*2);
    memset(dst+8+count*2,0,bytes-12-count*2);
    xr_ram_scalar_write(dst+bytes-4,4,~meta);
    return true;
}
