/* Build an orthogonal chassis frame from two directions. Keep the
 * fourth row and the normalization boundary owned by the caller. */
static inline void td_chassis_cross(CPUContext *_xr_cpu,RecompXmm a,RecompXmm b){
    xmm1=XMM_SHUFFLE(b,b,0xd2);
    xmm2=XMM_SHUFFLE(b,b,0xc9);
    xmm3=td_dot_product_lanes(XMM_SHUFFLE(a,a,0xd2),xmm2);
    xmm0=td_vec_SUB(td_dot_product_lanes(XMM_SHUFFLE(a,a,0xc9),xmm1),xmm3);
}
void sub_00121C00(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-72;
    RecompXmm a=XMM_MEM(eax),b=XMM_MEM(ecx);
    XMM_STORE(esp+8,a);XMM_STORE(esp+24,b);
    PUSH32(esp,esi);PUSH32(esp,edi);
    td_chassis_cross(_xr_cpu,a,b);
    eax=esp+48;
    XMM_STORE(eax,xmm0);
    PUSH32(esp,0x121c48);
    RECOMP_ABI_CALL(0x11640u,sub_00011640);
    td_chassis_cross(_xr_cpu,XMM_MEM(esp+48),XMM_MEM(esp+16));
    ecx=16;esi=esp+16;edi=ebx;
    XMM_STORE(esp+32,xmm0);
    xr_recomp_rep_move(4);
    POP32(esp,edi);eax=ebx;POP32(esp,esi);
    esp=frame;POP32(esp,frame);esp+=4;
}

/* Scale a force vector to a separate destination in 106D00 and 1084E0.
 * Capture the source before touching scratch or an overlapping result. */
void sub_00011610(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    g_ebp=g_seh_ebp=esp;
    ecx=(esp&~15u)-4;
    xmm1=XMM_MEM(edx);
    MEM_WRITEF(ecx,xmm0.f[0]);
    xmm0=XMM_SHUFFLE(xmm0,xmm0,0);
    /* One force scale drives both lane pairs. Keep the complete
     * broadcast in xmm0 because the caller can inspect it. */
    xmm1=td_ps_op(TD_PS_MUL,xmm1,xmm0);
    XMM_STORE(eax,xmm1);
    esp+=8;
}
