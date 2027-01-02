/* Impact path 12E4D0 -> 12D640 -> 1295B0. Rotate the component
 * around its supplied pivot. The final output may alias either input. */
#pragma once
void sub_000116E0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(esp&~15u)-72;
    PUSH32(esp,esi);PUSH32(esp,edi);
    MEM_WRITE32(esp+12,ecx);
    esi=ecx;edi=MEM_READ32(frame+12);
    for(unsigned i=0;i<4;i++){
        unsigned row=esi+i*16;
        RecompXmm a=XMM_SCALAR(MEM_READF(row));
        xmm0=td_ps_op(TD_PS_MUL_LEFT,XMM_SHUFFLE(a,a,0),XMM_MEM(edi));
        for(unsigned j=1;j<3;j++){
            a=XMM_SCALAR(MEM_READF(row+4*j));
            xmm1=td_ps_op(TD_PS_MUL_LEFT,XMM_SHUFFLE(a,a,0),XMM_MEM(edi+j*16));
            xmm0=td_vec_ADD(xmm0,xmm1);
        }
        if(i==3)xmm0=td_vec_ADD(xmm0,XMM_MEM(edi+48));
        XMM_STORE(esp+16+i*16,xmm0);
    }
    eax=MEM_READ32(frame+8);ecx=16;esi=esp+16;edi=eax;
    xr_recomp_rep_move(4);
    POP32(esp,edi);POP32(esp,esi);esp=frame+16;
}
void sub_001295B0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(esp&~15u)-132;
    unsigned local=esp+4;
    XMM_STORE(local,XMM_MEM(eax));
    xmm0=XMM_MEM(eax+16);
    PUSH32(esp,ebx);ebx=MEM_READ32(frame+8);
    XMM_STORE(local+16,xmm0);
    xmm0=XMM_MEM(eax+32);PUSH32(esp,esi);
    XMM_STORE(local+32,xmm0);
    xmm0=XMM_MEM(eax+48);eax=MEM_READ32(frame+12);
    PUSH32(esp,edi);esi=ecx;xmm1=XMM_MEM(esi);
    PUSH32(esp,eax);ecx=local+64;PUSH32(esp,ecx);
    xmm0=td_vec_SUB(xmm0,xmm1);ecx=local;
    XMM_STORE(local+48,xmm0);
    PUSH32(esp,0x1295ff);sub_000116E0();
    xmm1=XMM_MEM(esi);
    for(unsigned j=0;j<4;j++){
        xmm0=XMM_MEM(eax+j*16);
        if(j==3)xmm0=td_vec_ADD(xmm0,xmm1);
        XMM_STORE(local+j*16,xmm0);
    }
    edi=ebx;ecx=16;esi=local;xr_recomp_rep_move(4);
    POP32(esp,edi);POP32(esp,esi);eax=ebx;POP32(esp,ebx);
    esp=frame+16;
}
