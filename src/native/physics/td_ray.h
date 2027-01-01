/* Directed segment vs. triangle. Use the same ordered determinant and
 * barycentric thresholds as the collision engine. Preserve the scratch
 * words and the different register values on each early exit. */
#ifdef TD_RAY_RECORD
static void record_001B2230(TdTape *tape) {
#else
static void fast_001B2230(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_seh_ebp=g_ebp=frame;
    g_esp=(frame&~15u)-64;
    TdPage span_t_esp={0};
#define TD_RAY_IN(n) TD_STREAM_READF(span_t_esp,g_esp+(n))
#define TD_RAY_OUT(n,value) TD_STREAM_WRITEF(span_t_esp,g_esp+(n),value)
    RecompXmm a=XMM_MEM(g_ecx);
    g_ecx=MEM_READ32(frame+12);
    RecompXmm c=XMM_MEM(g_ecx);
    RecompXmm start=XMM_MEM(g_eax);
    RecompXmm finish=XMM_MEM(g_eax+16);
    g_edx=MEM_READ32(frame+8);
    RecompXmm b=XMM_MEM(g_edx);

    RecompXmm ac=td_vec_SUB(c,a);
    TD_STACK_STORE(g_esp+48,ac);
    RecompXmm direction=td_vec_SUB(finish,start);
    RecompXmm p=td_face_cross(direction,ac);
    RecompXmm ab=td_vec_SUB(b,a);
    RecompXmm prod=td_dot_product_lanes(ab,p);
    g_xmm0=p;
    g_xmm2=direction;
    g_xmm3=XMM_SCALAR(MEM_READF(0x3a6860));
    g_xmm4=ab;
    g_xmm5=start;
    g_xmm6=XMM_SHUFFLE(prod,prod,0x4e);
    g_xmm7=a;
    g_edx=g_esp+16;
    TD_RAY_OUT(16,(prod.f[0]+prod.f[1])+prod.f[2]);
    g_xmm1=XMM_SCALAR(TD_RAY_IN(16));
    if(g_xmm3.f[0]>=g_xmm1.f[0])goto miss;

    /* U must be above the lower tolerance and no higher than the upper. */
    g_xmm6=g_xmm1;
    g_xmm1.f[0]*=MEM_READF(0x3b1918);
    g_xmm6.f[0]*=MEM_READF(0x3b16a0);
    TD_RAY_OUT(12,g_xmm1.f[0]);
    RecompXmm offset=td_vec_SUB(start,a);
    prod=td_dot_product_lanes(offset,p);
    g_xmm5=offset;
    g_xmm0=XMM_SHUFFLE(prod,prod,0x4e);
    g_xmm1=prod;
    g_xmm1.f[0]=(prod.f[0]+prod.f[1])+prod.f[2];
    g_eax=g_esp+20;
    TD_RAY_OUT(20,g_xmm1.f[0]);
    g_xmm3=XMM_SCALAR(TD_RAY_IN(20));
    TD_RAY_OUT(28,g_xmm6.f[0]);
    if(g_xmm6.f[0]>=g_xmm3.f[0])goto miss;
    g_xmm7=XMM_SCALAR(TD_RAY_IN(12));
    if(g_xmm3.f[0]>g_xmm7.f[0])goto miss;

    /* V and the combined U+V share the same tolerances. */
    RecompXmm q=td_face_cross(offset,ab);
    g_xmm4=XMM_SHUFFLE(ab,ab,0xc9);
    g_xmm5=td_dot_product_lanes(XMM_SHUFFLE(offset,offset,0xd2),g_xmm4);
    prod=td_dot_product_lanes(direction,q);
    TD_STACK_STORE(g_esp+32,q);
    g_xmm1=XMM_SHUFFLE(prod,prod,0x4e);
    g_xmm2=prod;
    g_xmm2.f[0]=(prod.f[0]+prod.f[1])+prod.f[2];
    g_ecx=g_esp+24;
    TD_RAY_OUT(24,g_xmm2.f[0]);
    g_xmm0=XMM_SCALAR(TD_RAY_IN(24));
    if(g_xmm6.f[0]>=g_xmm0.f[0])goto miss;
    g_xmm0.f[0]+=g_xmm3.f[0];
    if(g_xmm0.f[0]>g_xmm7.f[0])goto miss;

    g_eax=g_esp+32;
    g_ecx=g_esp+48;
    g_seh_ebp=g_ebp=frame;
    PUSH32(g_esp,0x001b238au);
#ifdef TD_RAY_RECORD
    TD_EDGE(0,RECOMP_ABI_CALL(0x00013C60u,sub_00013C60));
#else
    fast_00013C60();
#endif
    span_t_esp=(TdPage){0};
    g_xmm1=XMM_SCALAR(TD_RAY_IN(28));
    if(g_xmm1.f[0]>=g_xmm0.f[0] || g_xmm0.f[0]>TD_RAY_IN(12))goto miss;

    g_xmm1=XMM_SCALAR(MEM_READF(0x3b168c));
    g_xmm1.f[0]/=TD_RAY_IN(16);
    g_edx=MEM_READ32(frame+16);
    g_eax=MEM_READ32(frame+20);
    g_ecx=MEM_READ32(frame+24);
    g_xmm2=g_xmm1;
    g_xmm2.f[0]*=g_xmm0.f[0];
    g_xmm0=XMM_SCALAR(TD_RAY_IN(20));
    g_xmm0.f[0]*=g_xmm1.f[0];
    MEM_WRITEF(g_edx,g_xmm2.f[0]);
    MEM_WRITEF(g_eax,g_xmm0.f[0]);
    g_xmm0=XMM_SCALAR(TD_RAY_IN(24));
    g_xmm0.f[0]*=g_xmm1.f[0];
    MEM_WRITEF(g_ecx,g_xmm0.f[0]);
    SET_LO8(g_eax,1);
    goto done;
miss:
    SET_LO8(g_eax,0);
done:
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
#undef TD_RAY_IN
#undef TD_RAY_OUT
}
