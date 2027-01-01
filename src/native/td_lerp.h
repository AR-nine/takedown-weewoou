/* Lerp four components without contraction or changing the order of
 * the guest reads. The second read of the origin can observe a change. */
#ifndef TD_LERP_RECORD
static inline RecompXmm td_lerp_lanes(RecompXmm end,RecompXmm origin,
                                      RecompXmm scale,RecompXmm base) {
#ifdef ESPRESSO
    /* Bound the exponent so a cancellation, multiplication and second
     * cancellation cannot underflow on the paired path. Include +/-0. */
    uint32_t mag=scale.u[0]<<1;
    bool safe=!mag || mag-(103u<<24)<(48u<<24);
#pragma GCC unroll 4
    for (unsigned i=0;i<4;i++) {
        uint32_t a=end.u[i]<<1,b=origin.u[i]<<1,c=base.u[i]<<1;
        safe &= (!a || a-(95u<<24)<(64u<<24)) &&
                (!b || b-(95u<<24)<(64u<<24)) &&
                (!c || c-(95u<<24)<(64u<<24));
    }
    if (__builtin_expect(safe,1)) {
        RecompXmm out;
#pragma GCC unroll 2
        for (unsigned i=0;i<4;i+=2) {
            float lo,hi;
            __asm__ (
                ".machine push\n\t.machine gekko\n\t"
                "ps_merge00 %0,%2,%3\n\t"
                "ps_merge00 %1,%4,%5\n\t"
                "ps_sub %0,%0,%1\n\t"
                "ps_muls0 %0,%0,%6\n\t"
                "ps_merge00 %1,%7,%8\n\t"
                "ps_add %0,%0,%1\n\t"
                "ps_merge11 %1,%0,%0\n\t.machine pop"
                : "=&f"(lo),"=&f"(hi)
                : "f"(end.f[i]),"f"(end.f[i+1]),"f"(origin.f[i]),"f"(origin.f[i+1]),
                  "f"(scale.f[0]),"f"(base.f[i]),"f"(base.f[i+1]));
            out.f[i]=lo; out.f[i+1]=hi;
        }
        return out;
    }
#endif
    return td_vec_ADD(td_vec_MUL(td_vec_SUB(end,origin),scale),base);
}
static void fast_000340E0(void) {
#else
static void record_000340E0(TdTape *tape) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t frame=g_ebp;
    PUSH32(g_esp,frame);
    frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-24;
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);
    g_esi=MEM_READ32(frame+8);
    g_edi=MEM_READ32(frame+12);
    RecompXmm end=XMM_MEM(g_edi);
    RecompXmm origin=XMM_MEM(g_esi);
    RecompXmm t=XMM_SCALAR(MEM_READF(frame+16));
    g_xmm1=XMM_SHUFFLE(t,t,0);
    RecompXmm base=XMM_MEM(g_esi);
    g_xmm0=td_lerp_lanes(end,origin,g_xmm1,base);

    /* The epilogue pops EDI between the Z and W stores. Preserve that
     * boundary even when the output aliases the aligned scratch frame. */
    const uint32_t scratch=g_esp+16;
    XMM_STORE(scratch,g_xmm0);
    TdPage page={scratch,xr_vector_span(_xr_cpu,scratch,16,XR_ACCESS_READ)};
    TdPage destination=td_page(_xr_cpu,g_eax);
#pragma GCC unroll 4
    for (unsigned i=0;i<16;i+=4) {
        g_edx=TD_FRAME_READ32(scratch+i);
        if (!i) g_ecx=g_eax;
        if (i==12) POP32(g_esp,g_edi);
        TD_STREAM_WRITE32(destination,g_ecx+i,g_edx);
    }
    POP32(g_esp,g_esi);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
}
