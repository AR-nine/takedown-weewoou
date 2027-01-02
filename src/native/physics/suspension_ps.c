/* In-place scale and forward copy used by contact solvers 112E70 and
 * 113960. A partial overlap observes writes from the preceding lane. */
void sub_000115C0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-12;
    xmm1=XMM_MEM(ecx);
    MEM_WRITEF(esp+8,xmm0.f[0]);
    PUSH32(esp,esi);
    xmm0=XMM_SHUFFLE(xmm0,xmm0,0);
    xmm1=td_ps_op(TD_PS_MUL,xmm1,xmm0);
    XMM_STORE(ecx,xmm1);
    edx=eax;
    /* Keep the guest forward-copy semantics for partial overlap. */
    if(ecx>=4096 && ecx<=XR_KERNEL_DATA_BASE-16 && edx>=4096 &&
       edx<=XR_KERNEL_DATA_BASE-16 && (edx<=ecx || edx-ecx>=16)){
        /* A partially overlapping forward move repeats the first lanes.
         * Read those from the register before publishing the result. */
        if(edx!=ecx)XMM_STORE(edx,xmm1);
        ecx=xmm1.u[3];
    }else if(ecx>=4096 && edx>ecx && edx<=XR_KERNEL_DATA_BASE-16 &&
             edx-ecx<16 && !((edx-ecx)&3u)){
        unsigned distance=(edx-ecx)/4;
        RecompXmm copy=xmm1;
        for(unsigned i=distance;i<4;i++)copy.u[i]=copy.u[i-distance];
        XMM_STORE(edx,copy);
        ecx=copy.u[3];
    }else{
        for(unsigned i=0;i<3;i++)MEM_WRITE32(edx+4*i,MEM_READ32(ecx+4*i));
        ecx=MEM_READ32(ecx+12);
        MEM_WRITE32(edx+12,ecx);
    }
    POP32(esp,esi);
    esp=frame+8;
}
