/* Wheel/contact point velocity, V + Omega x (P - center).
 * The caller can consume the intermediate shuffles and the W lane. */
#ifdef TD_VELOCITY_RECORD
static void record_001066A0(TdTape *tape) {
#else
static void fast_001066A0(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-28;
    TdPage body={0},basis={0},span_t_esp={0};
    uint32_t center=TD_STREAM_READ32(body,g_ecx+0x204)+48;
    g_xmm2=TD_VECTOR_LOAD(body,g_ecx+0xB0);
    PUSH32(g_esp,g_esi);

    /* The fourth word precedes Z on the stack, even for aliasing inputs. */
    MEM_WRITE32(g_esp+16,TD_STREAM_READ32(basis,center));
    MEM_WRITE32(g_esp+20,TD_STREAM_READ32(basis,center+4));
    uint32_t z=TD_STREAM_READ32(basis,center+8);
    MEM_WRITE32(g_esp+28,TD_STREAM_READ32(basis,center+12));
    g_edx=MEM_READ32(frame+8);
    RecompXmm point=XMM_MEM(g_edx);
    MEM_WRITE32(g_esp+24,z);
    RecompXmm arm=td_vec_SUB(point,TD_STACK_LOAD(g_esp+16));
    RecompXmm omega=TD_VECTOR_LOAD(body,g_ecx+0xD0);
    RecompXmm a=XMM_SHUFFLE(omega,omega,0xC9);
    g_xmm1=XMM_SHUFFLE(arm,arm,0xD2);
    g_xmm3=XMM_SHUFFLE(arm,arm,0xC9);
    g_xmm4=td_dot_product_lanes(XMM_SHUFFLE(omega,omega,0xD2),g_xmm3);
    RecompXmm v=td_vec_SUB(td_dot_product_lanes(a,g_xmm1),g_xmm4);
    g_xmm0=td_vec_ADD(v,g_xmm2);
    XMM_STORE(g_eax,g_xmm0);
    POP32(g_esp,g_esi);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=8;
}
