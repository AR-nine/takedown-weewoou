#pragma once
/* The sector loop already has this descriptor in registers. Emit its
 * ABI mirror with one mapping instead of four guest stack operations. */
static inline void td_world_packet(CPUContext *_xr_cpu,unsigned ret){
    unsigned sp=g_esp;
    uint8_t *dst=sp>=4112?xr_vector_span(_xr_cpu,sp-16,16,XR_ACCESS_WRITE):NULL;
    if(!dst){
        PUSH32(g_esp,g_eax);
        PUSH32(g_esp,g_ecx);
        PUSH32(g_esp,g_edx);
        PUSH32(g_esp,ret);
        return;
    }
    xr_ram_scalar_write(dst+12,4,g_eax);
    xr_ram_scalar_write(dst+8,4,g_ecx);
    xr_ram_scalar_write(dst+4,4,g_edx);
    xr_ram_scalar_write(dst,4,ret);
    g_esp=sp-16;
}
