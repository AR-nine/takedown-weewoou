/* Compute a triangle normal and run the in-place unit vector kernel.
 * The normalizer overwrites XMM0..3 before any of them is read.
 * Both calls are covered by one replay of the parent's memory events. */
#ifdef TD_FACE_NORMAL_RECORD
static void record_001B0FE0(TdTape *tape) {
#else
static void fast_001B0FE0(void) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t frame=g_ebp;
    PUSH32(g_esp,frame);
    frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-16;

    RecompXmm origin=XMM_MEM(g_eax);
    g_edx=MEM_READ32(frame+8);
    RecompXmm p=XMM_MEM(g_ecx);
    RecompXmm q=XMM_MEM(g_edx);
    RecompXmm cross=td_face_cross(td_vec_SUB(p,origin),td_vec_SUB(q,origin));
    g_eax=g_esp;
    XMM_STORE(g_esp,cross);
    PUSH32(g_esp,0x001b1026);
#ifdef TD_FACE_NORMAL_RECORD
    record_00011640(tape);
#else
    fast_00011640();
#endif

    /* Keep the producer's ordering even if the output aliases scratch. */
    g_ecx=MEM_READ32(g_esp);
    g_edx=MEM_READ32(g_esp+4);
    g_eax=g_esi;
    MEM_WRITE32(g_eax,g_ecx);
    g_ecx=MEM_READ32(g_esp+8);
    MEM_WRITE32(g_eax+4,g_edx);
    g_edx=MEM_READ32(g_esp+12);
    MEM_WRITE32(g_eax+8,g_ecx);
    MEM_WRITE32(g_eax+12,g_edx);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
}
