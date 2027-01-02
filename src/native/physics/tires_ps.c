/* Signed direction cosine clamp shared by the 10C3B0 and FF160
 * vehicle paths. Bounds come from the guest build, not hardcoded +/-1. */
TD_NATIVE_ENTRY(000FF0E0){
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

/* Angle between two directions, including the live x87 stack slots.
 * The angular response consumes degrees and rounds atan2 to single first. */
void sub_000FF160(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-48;
    RecompXmm axis[2]={XMM_MEM(eax),XMM_MEM(ecx)};
    #pragma GCC unroll 2
    for(unsigned j=0;j<2;j++){
        RecompXmm p=td_dot_product_lanes(axis[j],axis[j]);
        float inv=1.f/sqrtf((p.f[0]+p.f[1])+p.f[2]);
        if(!j)xmm4=XMM_SHUFFLE(p,p,0x4e);
        else xmm3=XMM_SHUFFLE(p,p,0x4e);
        p.f[0]=inv;
        MEM_WRITEF(esp+12,inv);
        XMM_STORE(esp+32-16*j,td_ps_op(TD_PS_MUL,axis[j],XMM_SHUFFLE(p,p,0)));
    }
    eax=esp+16;ecx=esp+32;edx=esp+12;
    PUSH32(esp,0xff204);
    TD_NATIVE_CALL(000FF0E0);
    float cosine=xmm0.f[0];
    xmm1=xmm0;
    xmm1.f[0]=cosine*cosine;
    float sine=sqrtf(MEM_READF(0x3b168c)-xmm1.f[0]);
    MEM_WRITEF(esp+12,cosine);MEM_WRITEF(esp+8,sine);
    double arc=atan2((double)cosine,(double)sine);
    g_fp_stack[(g_fp_top+7)&7]=arc;
    g_fp_stack[(g_fp_top+6)&7]=sine;
    MEM_WRITEF(esp+4,(float)arc);
    xmm0=XMM_SCALAR((MEM_READF(0x39a25c)-(float)arc)*MEM_READF(0x395d78));
    esp=frame+8;
}
