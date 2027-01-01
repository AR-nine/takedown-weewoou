/* Direction transform. All four lanes of each basis row participate,
 * but translating the origin would change the reflection vectors. */
#ifdef TD_DIRECTION_RECORD
static void record_00031330(TdTape *tape) {
#else
static void fast_00031330(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-24;
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);
    g_esi=MEM_READ32(frame+8);
    g_edi=MEM_READ32(frame+12);

    TdPage matrix={0},direction={0},span_t_esp={0};
    RecompXmm scale=XMM_SCALAR(TD_STREAM_READF(direction,g_edi));
    RecompXmm row=TD_VECTOR_LOAD(matrix,g_esi);
    RecompXmm sum=td_ps_op(TD_PS_MUL_LEFT,XMM_SHUFFLE(scale,scale,0),row),term;
#pragma GCC unroll 2
    for(unsigned i=1;i<=2;i++){
        scale=XMM_SCALAR(TD_STREAM_READF(direction,g_edi+4*i));
        row=TD_VECTOR_LOAD(matrix,g_esi+16*i);
        term=td_ps_op(TD_PS_MUL_LEFT,XMM_SHUFFLE(scale,scale,0),row);
        sum=td_vec_ADD(sum,term);
    }
    g_xmm0=sum;
    g_xmm1=term;
    TD_STACK_STORE(g_esp+16,sum);
    g_ecx=g_eax;
#pragma GCC unroll 3
    for(unsigned i=0;i<3;i++){
        g_edx=TD_STREAM_READ32(span_t_esp,g_esp+16+4*i);
        MEM_WRITE32(g_ecx+4*i,g_edx);
    }
    g_edx=TD_STREAM_READ32(span_t_esp,g_esp+28);
    POP32(g_esp,g_edi);
    MEM_WRITE32(g_ecx+12,g_edx);
    POP32(g_esp,g_esi);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
}
