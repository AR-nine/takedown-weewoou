/* Signed direction cosine clamp shared by the 10C3B0 and FF160
 * vehicle paths. Bounds come from the guest build, not hardcoded +/-1. */
void sub_000FF0E0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    edx=esp=(frame&~15u)-16;
    RecompXmm a=XMM_MEM(eax);
    RecompXmm p=td_dot_product_lanes(XMM_MEM(ecx),a);
    xmm1=XMM_SHUFFLE(p,p,0x39);
    xmm2=XMM_SHUFFLE(xmm1,xmm1,0x39);
    float d=(p.f[0]+p.f[1])+p.f[2];
    MEM_WRITEF(edx,d);
    float hi=MEM_READF(0x3b168c),lo=MEM_READF(0x3b16c0);
    MEM_WRITEF(edx+4,hi);MEM_WRITEF(edx+8,lo);
    d=d>lo?d:lo;
    xmm0=XMM_SCALAR(d<hi?d:hi);
    MEM_WRITEF(edx+12,xmm0.f[0]);
    esp=frame+8;
}
