/* Moment about the vehicle origin, (P - center) x force.
 * The two cyclic products are rounded individually before subtraction. */
#ifdef TD_TORQUE_RECORD
static void record_00106590(TdTape *tape) {
#else
static void fast_00106590(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-16;
    TdPage basis={0},span_t_esp={0};
    uint32_t center=MEM_READ32(g_eax+0x204)+48;
    uint32_t x=TD_STREAM_READ32(basis,center);
    uint32_t y=TD_STREAM_READ32(basis,center+4);
    MEM_WRITE32(g_esp,x);
    uint32_t z=TD_STREAM_READ32(basis,center+8);
    MEM_WRITE32(g_esp+4,y);
    uint32_t w=TD_STREAM_READ32(basis,center+12);
    g_ecx=MEM_READ32(frame+12);
    RecompXmm point=XMM_MEM(g_ecx);
    MEM_WRITE32(g_esp+8,z);
    g_edx=MEM_READ32(frame+16);
    MEM_WRITE32(g_esp+12,w);
    RecompXmm arm=td_vec_SUB(point,TD_STACK_LOAD(g_esp));
    g_eax=MEM_READ32(frame+8);
    RecompXmm force=XMM_MEM(g_edx);
    RecompXmm a=XMM_SHUFFLE(arm,arm,0xC9);
    g_xmm1=XMM_SHUFFLE(force,force,0xD2);
    g_xmm2=XMM_SHUFFLE(force,force,0xC9);
    g_xmm3=td_dot_product_lanes(XMM_SHUFFLE(arm,arm,0xD2),g_xmm2);
    g_xmm0=td_vec_SUB(td_dot_product_lanes(a,g_xmm1),g_xmm3);
    XMM_STORE(g_eax,g_xmm0);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=16;
}
