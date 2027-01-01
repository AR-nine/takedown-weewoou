/* Normalize a traffic direction in place and return its original XYZ
 * length. Keep W in the scaled result and retain the scalar reciprocal. */
#ifdef TD_UNIT_RECORD
static void record_0002C0D0(TdTape *tape) {
#else
static void fast_0002C0D0(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-32;
    TdPage span_t_esp={0};
    RecompXmm v=XMM_MEM(g_eax);
    RecompXmm sq=td_dot_product_lanes(v,v);
    g_xmm3=XMM_SHUFFLE(sq,sq,0x4E);
    sq.f[0]=(sq.f[0]+sq.f[1])+sq.f[2];
    TD_STACK_STORE(g_esp+16,sq);
    TD_STREAM_WRITEF(span_t_esp,g_esp+16,sqrtf(sq.f[0]));
    RecompXmm length=TD_STACK_LOAD(g_esp+16);
    g_edx=0x386194;
    RecompXmm r=XMM_SCALAR(MEM_READF(g_edx));
    g_ecx=g_esp+12;
    TD_STREAM_WRITEF(span_t_esp,g_ecx,length.f[0]);
    r.f[0]/=length.f[0];
    g_xmm2=XMM_SHUFFLE(r,r,0);
    g_xmm0=XMM_SCALAR(TD_STREAM_READF(span_t_esp,g_ecx));
    g_xmm1=td_ps_op(TD_PS_MUL,v,g_xmm2);
    XMM_STORE(g_eax,g_xmm1);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
}
