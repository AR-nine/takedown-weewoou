/* Each grid cell links signed byte indices into a list of 144-byte
 * bounds and draw records. Replay the paired plane test inside this
 * kernel. The state setup and draw calls have external side effects. */
#ifdef TD_VISIBILITY_RECORD
#define TD_VIS_EDGE(va,fn) TD_EDGE(0,RECOMP_ABI_CALL(va,fn))
static void record_001AD5E0(TdTape *tape) {
#else
#define TD_VIS_EDGE(va,fn) RECOMP_ABI_CALL(va,fn)
static void fast_001AD5E0(void) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t saved_frame = g_seh_ebp;
    const uint32_t row = MEM_READ32(g_esp+8);
    g_edx = MEM_READ32(g_esp+12);
    PUSH32(g_esp,g_ebx);
    PUSH32(g_esp,saved_frame);
    const uint32_t scene = MEM_READ32(g_esp+12);
    g_ecx = MEM_READ32(scene+0x1c4);
    g_eax = row*169u+g_edx;
    SET_LO8(g_eax,MEM_READ8(g_ecx+0x180+g_eax));
    SET_LO8(g_ebx,0);

    /* A negative head skips even the two additional stack saves.
     * The guest observes the high bytes of EAX and EBX at call edges. */
    if (LO8(g_eax)<128u) {
        PUSH32(g_esp,g_esi);
        PUSH32(g_esp,g_edi);
        do {
            const unsigned index = LO8(g_eax);
            g_edx = MEM_READ32(g_esp+24);
            g_eax = MEM_READ32(scene+0xc4+4*g_edx);
            g_ecx = MEM_READ32(g_eax+0x5c);
            SET_LO8(g_eax,MEM_READ8(g_esp+32));
            g_edi = g_ecx+144u*index;
            if (!LO8(g_eax)) {
                PUSH32(g_esp,g_edi);
                PUSH32(g_esp,0x4d67f0);
                PUSH32(g_esp,0x001ad63c);
#ifdef TD_VISIBILITY_RECORD
                record_001B23F0(tape);
#else
                fast_001B23F0();
#endif
                g_esp += 8;
            }

            /* A nonzero bypass byte also makes EAX nonzero. Set up
             * the cell only when its first visible record is found. */
            if (g_eax) {
                if (!LO8(g_ebx)) {
                    g_ecx = MEM_READ32(scene+0x1c4);
                    g_edx = MEM_READ32(g_esp+28);
                    const int32_t slot = MEM_READS16(g_ecx+0x84+2*g_edx);
                    g_ecx = MEM_READ32(0x7397b4);
                    g_edx = MEM_READ32(g_ecx+8);
                    g_esi = g_edx+40u*(uint32_t)slot;
                    g_eax = 0x549e50;
                    PUSH32(g_esp,0x001ad672);
                    TD_VIS_EDGE(0x0003A3C0u,sub_0003A3C0);
                    SET_LO8(g_ebx,1);
                }
                g_eax = MEM_READ32(g_edi+0x88);
                g_ecx = MEM_READ32(g_edi+0x84);
                g_edx = MEM_READ32(g_edi+0x80);
                PUSH32(g_esp,g_eax);
                PUSH32(g_esp,g_ecx);
                PUSH32(g_esp,g_edx);
                PUSH32(g_esp,0x001ad68e);
                TD_VIS_EDGE(0x001D7D10u,sub_001D7D10);
                g_esp += 12;
            }
            /* The draw may change the list. Follow its link afterwards. */
            SET_LO8(g_eax,MEM_READ8(g_edi+0x8c));
        } while (LO8(g_eax)<128u);
        POP32(g_esp,g_edi);
        POP32(g_esp,g_esi);
    }
    POP32(g_esp,saved_frame);
    POP32(g_esp,g_ebx);
    g_esp += 20;
}
#undef TD_VIS_EDGE
