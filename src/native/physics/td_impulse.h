/* Apply a collision impulse at the contact point. Update the linear
 * accumulator before re-reading the impulse for the angular component,
 * since it may alias the accumulator. */
#ifdef TD_IMPULSE_RECORD
static void record_00106500(TdTape *tape) {
#else
static void fast_00106500(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-28;
    TdPage body={0},basis={0},span_t_esp={0};
    RecompXmm delta=XMM_MEM(g_ecx);
    RecompXmm linear=TD_VECTOR_LOAD(body,g_eax+0x110);
    XMM_STORE(g_eax+0x110,td_vec_ADD(linear,delta));
    uint32_t center=TD_STREAM_READ32(body,g_eax+0x204)+48;
    PUSH32(g_esp,g_esi);
    MEM_WRITE32(g_esp+16,TD_STREAM_READ32(basis,center));
    MEM_WRITE32(g_esp+20,TD_STREAM_READ32(basis,center+4));
    uint32_t z=TD_STREAM_READ32(basis,center+8);
    MEM_WRITE32(g_esp+28,TD_STREAM_READ32(basis,center+12));
    g_edx=MEM_READ32(frame+8);
    RecompXmm point=XMM_MEM(g_edx);
    MEM_WRITE32(g_esp+24,z);
    RecompXmm radius=td_vec_SUB(point,TD_STACK_LOAD(g_esp+16));
    delta=XMM_MEM(g_ecx);
    g_xmm2=XMM_SHUFFLE(delta,delta,0xC9);
    RecompXmm positive=td_dot_product_lanes(XMM_SHUFFLE(radius,radius,0xC9),
                                           XMM_SHUFFLE(delta,delta,0xD2));
    RecompXmm angular=TD_VECTOR_LOAD(body,g_eax+0x120);
    g_xmm3=td_dot_product_lanes(XMM_SHUFFLE(radius,radius,0xD2),g_xmm2);
    g_xmm0=td_vec_SUB(positive,g_xmm3);
    g_xmm1=td_vec_ADD(angular,g_xmm0);
    XMM_STORE(g_eax+0x120,g_xmm1);
    POP32(g_esp,g_esi);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=8;
}
