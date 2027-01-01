/* Normalize XYZ in place. W receives the same scale, but is excluded
 * from the length. The caller can observe both the aligned scratch
 * vector and the published inner frame after the local EBP pop. */
#ifdef TD_NORMALIZE_RECORD
static void record_00011640(TdTape *tape) {
#else
static void fast_00011640(void) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t frame=g_ebp;
    PUSH32(g_esp,frame);
    frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-16;

    RecompXmm v=XMM_MEM(g_eax);
    RecompXmm squares=td_vec_MUL(v,v);
    g_xmm3=XMM_SHUFFLE(squares,squares,0x4e);
    squares.f[0]=(squares.f[0]+squares.f[1])+squares.f[2];
    XMM_STORE(g_esp,squares);
    /* An estimate or zero-length shortcut changes degenerate triangles. */
    MEM_WRITEF(g_esp,sqrtf(squares.f[0]));
    RecompXmm scratch=XMM_MEM(g_esp);
    g_ecx=0x3832ac;
    RecompXmm numer=XMM_SCALAR(MEM_READF(g_ecx));
    g_xmm0=XMM_SHUFFLE(numer,numer,0);
    g_xmm0.f[0]=numer.f[0]/scratch.f[0];
    g_xmm2=XMM_SHUFFLE(g_xmm0,g_xmm0,0);
    g_xmm1=td_ps_op(TD_PS_MUL,v,g_xmm2);
    XMM_STORE(g_eax,g_xmm1);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
}
