/* The first destination receives an exact MOVAPS copy. The second is a
 * forward word copy after the saved ESI push. Either target can overlap
 * the source or stack, so integer lanes must stay in guest store order. */
#ifdef TD_COPY_RECORD
static void record_000116A0(TdTape *tape) {
#else
static void fast_000116A0(void) {
#endif
    XR_RECOMP_CONTEXT();
    const uint32_t mid = g_ecx, out = g_eax;
    g_edx = MEM_READ32(g_esp+4);
    g_xmm0 = XMM_MEM(g_edx);
    XMM_STORE(mid,g_xmm0);
    PUSH32(g_esp,g_esi);

    /* A single access check per regular span. MMIO, unaligned and
     * cross-page transfers keep the precise guest accesses. */
    TdPage page = {mid,xr_vector_span(_xr_cpu,mid,16,XR_ACCESS_READ)};
    TdPage destination = td_page(_xr_cpu,out);
#pragma GCC unroll 4
    for (unsigned i=0; i<16; i+=4) {
        uint32_t word = TD_FRAME_READ32(mid+i);
        if (!i) g_edx = out;
        if (i==12) g_ecx = word;
        else g_esi = word;
        TD_STREAM_WRITE32(destination,out+i,word);
    }
    POP32(g_esp,g_esi);
    g_esp += 8;
}
