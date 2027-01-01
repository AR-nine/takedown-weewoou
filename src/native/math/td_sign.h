/* Scene vector negate. The guest writes a broadcast XOR mask through
 * its stack before loading the input, which can already alias the output. */
#ifdef TD_SIGN_RECORD
static void record_00011570(TdTape *tape) {
#else
static void fast_00011570(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-28;
    PUSH32(g_esp,g_esi);
    MEM_WRITE32(g_esp+12,0x80000000u);
    g_esi=MEM_READ32(frame+8);
    TdPage span_t_esp={0};
    RecompXmm mask=XMM_SCALAR(TD_STREAM_READF(span_t_esp,g_esp+12));
    g_xmm0=td_ps_sign(XMM_SHUFFLE(mask,mask,0),XMM_MEM(g_esi));
    TD_STACK_STORE(g_esp+16,g_xmm0);
    g_ecx=g_eax;
#pragma GCC unroll 4
    for(unsigned i=0;i<4;i++){
        g_edx=TD_STREAM_READ32(span_t_esp,g_esp+16+4*i);
        MEM_WRITE32(g_ecx+4*i,g_edx);
    }
    POP32(g_esp,g_esi);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=8;
}
