/* Keep the complete four-lane product. The final sum uses XYZ only,
 * but W and both rotations remain visible in the caller's registers. */
#ifndef TD_DOT_RECORD
static inline RecompXmm td_dot_product_lanes(RecompXmm a,RecompXmm b) {
#ifdef ESPRESSO
    if (__builtin_expect(td_ps_vector(a) && td_ps_vector(b),1)) {
        RecompXmm out;
#pragma GCC unroll 2
        for (unsigned i=0; i<4; i+=2) {
            float lo,hi;
            __asm__ (
                ".machine push\n\t.machine gekko\n\t"
                "ps_merge00 %0,%2,%3\n\t"
                "ps_merge00 %1,%4,%5\n\t"
                "ps_mul %0,%0,%1\n\t"
                "ps_merge11 %1,%0,%0\n\t.machine pop"
                : "=&f"(lo),"=&f"(hi)
                : "f"(a.f[i]),"f"(a.f[i+1]),"f"(b.f[i]),"f"(b.f[i+1]));
            out.f[i]=lo; out.f[i+1]=hi;
        }
        return out;
    }
#endif
    return td_vec_MUL(a,b);
}
static void fast_00013C60(void) {
#else
static void record_00013C60(TdTape *tape) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t frame=g_ebp;
    PUSH32(g_esp,frame);
    frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-16;
    RecompXmm b=XMM_MEM(g_eax);
    RecompXmm a=XMM_MEM(g_ecx);
    RecompXmm p=td_dot_product_lanes(a,b);
    g_xmm1=XMM_SHUFFLE(p,p,0x39);
    g_xmm2=XMM_SHUFFLE(g_xmm1,g_xmm1,0x39);
    g_edx=g_esp+12;
    MEM_WRITEF(g_edx,(p.f[0]+p.f[1])+p.f[2]);
    g_xmm0=XMM_SCALAR(MEM_READF(g_edx));
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
}
