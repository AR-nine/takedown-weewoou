void td_vehicle_mesh(CPUContext *_xr_cpu) {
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
