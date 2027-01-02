/* Flush the material selected by the engine before an indexed draw.
 * All dirty lists and desired values share one guest page. A clean
 * stage needs just its queue count and the final binding comparison.
 * A setter can change a queue or the guest mappings, so read the live
 * count after it returns and discard all cached pointers at that edge. */
#ifdef TD_DRAW_STATE_RECORD
#define TD_DRAW_EDGE(va,fn) TD_EDGE(0,RECOMP_ABI_CALL(va,fn))
static void record_001D7040(TdTape *tape) {
#else
#define TD_DRAW_EDGE(va,fn) RECOMP_ABI_CALL(va,fn)
static void fast_001D7040(void) {
#endif
    XR_RECOMP_CONTEXT();
#ifndef TD_DRAW_STATE_RECORD
    extern bool td_material_ready(CPUContext *);
    if(td_material_ready(_xr_cpu))return;
#endif
    uint32_t saved_frame = g_seh_ebp;
    TdPage page = td_page(_xr_cpu,0x75d000u);
    PUSH32(g_esp,g_ecx);
    g_eax = TD_FRAME_READ32(0x75db60u);
    PUSH32(g_esp,g_ebx);
    PUSH32(g_esp,saved_frame);
    g_ebx = 0;
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);

    /* Render states are indexed by the queued state ID. Even an
     * unchanged value consumes its entry and clears its dirty flag. */
    if (g_eax) {
        g_edi = 0;
        do {
            g_esi = TD_FRAME_READ32(0x75de20u+4*g_edi);
            g_eax = TD_FRAME_READ32(0x75d4a0u+4*g_esi);
            if (g_eax != MEM_READ32(0x35fb58u+4*g_esi)) {
                PUSH32(g_esp,g_eax);
                PUSH32(g_esp,g_esi);
                PUSH32(g_esp,0x001d7070u);
                TD_DRAW_EDGE(0x00355390u,sub_00355390);
                page = td_page(_xr_cpu,0x75d000u);
            }
            g_eax = TD_FRAME_READ32(0x75db60u);
            ++g_edi;
            TD_FRAME_WRITE32(0x75db80u+4*g_esi,g_ebx);
        } while (g_edi<g_eax);
        TD_FRAME_WRITE32(0x75db60u,g_ebx);
    }

    /* The engine interleaves the four stages by state ID. The device
     * stores 32 consecutive states per stage. The saved ECX slot doubles
     * as the stage base and becomes the caller's ECX on return. */
    for (g_edi=0; g_edi<4; ++g_edi) {
        g_eax = TD_FRAME_READ32(0x75d940u+4*g_edi);
        if (!g_eax) continue;
        g_edx = g_edi*32u;
        MEM_WRITE32(g_esp+16,g_edx);
        g_ebx = 0x75d2a0u+4*g_edi;
        uint32_t item = 0;
        for (;;) {
            g_eax = TD_FRAME_READ32(g_ebx);
            g_esi = 4*g_edi+16*g_eax;
            g_ecx = TD_FRAME_READ32(0x75d740u+g_esi);
            g_edx += g_eax;
            if (g_ecx != MEM_READ32(0x35d498u+4*g_edx)) {
                PUSH32(g_esp,g_ecx);
                PUSH32(g_esp,g_eax);
                PUSH32(g_esp,g_edi);
                PUSH32(g_esp,0x001d70d4u);
                TD_DRAW_EDGE(0x00355610u,sub_00355610);
                page = td_page(_xr_cpu,0x75d000u);
            }
            g_eax = TD_FRAME_READ32(0x75d940u+4*g_edi);
            ++item;
            g_ebx += 16;
            TD_FRAME_WRITE32(0x75d960u+g_esi,0);
            if (item>=g_eax) break;
            g_edx = MEM_READ32(g_esp+16);
        }
        TD_FRAME_WRITE32(0x75d940u+4*g_edi,0);
    }

    /* Publish the new texture before entering the device setter. */
    TdPage bound = {0};
    for (g_esi=0; g_esi<4; ++g_esi) {
        g_eax = TD_FRAME_READ32(0x75db70u+4*g_esi);
        const uint32_t slot = 0x41aa34u+4*g_esi;
        if (TD_STREAM_READ32(bound,slot)==g_eax) continue;
        PUSH32(g_esp,g_eax);
        PUSH32(g_esp,g_esi);
        TD_STREAM_WRITE32(bound,slot,g_eax);
        PUSH32(g_esp,0x001d711eu);
        TD_DRAW_EDGE(0x0034DCA0u,sub_0034DCA0);
        page = td_page(_xr_cpu,0x75d000u);
        bound = (TdPage){0};
    }
    POP32(g_esp,g_edi);
    POP32(g_esp,g_esi);
    POP32(g_esp,saved_frame);
    POP32(g_esp,g_ebx);
    POP32(g_esp,g_ecx);
    g_esp += 4;
}
#undef TD_DRAW_EDGE
