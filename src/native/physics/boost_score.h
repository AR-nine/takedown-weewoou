/* Score/Boost/Drift and oncoming share the distance tiers and grant.
 * Track total earned before capping the available reserve. */
#pragma once
void sub_00192D20(void){
    XR_RECOMP_CONTEXT();
    ecx=MEM_READ32(eax);edx=MEM_READ32(eax+24);
    MEM_WRITE32(eax+8,ecx);MEM_WRITEF(eax,xmm0.f[0]);
    ecx=MEM_READ32(edx+12);
    PUSH32(esp,ebx);SET_LO8(ebx,MEM_READ8(eax+17));
    MEM_WRITE32(eax+4,ecx);
    ecx=(uint32_t)(int32_t)MEM_READS8(eax+19);
    PUSH32(esp,esi);esi=(uint32_t)(int32_t)(int8_t)ebx;
    edx=ecx-1;
    if((int32_t)esi<(int32_t)edx&&ecx){
        edx=MEM_READ32(eax+12)+4*ecx;
        do{
            edx-=4;ecx--;
            if(xmm0.f[0]>=MEM_READF(edx)){
                MEM_WRITE8(eax+18,LO8(ebx));MEM_WRITE8(eax+17,LO8(ecx));break;
            }
        }while(ecx);
    }
    POP32(esp,esi);POP32(esp,ebx);esp+=4;
}
void sub_0017A530(void){
    XR_RECOMP_CONTEXT();
    eax=0x4a71a0;PUSH32(esp,0x17a53a);RECOMP_ABI_CALL(0x00017310u,sub_00017310);
    if(!LO8(eax)){
        xmm1=XMM_SCALAR(MEM_READF(esi+76));eax=MEM_READ32(0x4d5370);
        xmm1.f[0]+=MEM_READF(esi+72);xmm1.f[0]*=MEM_READF(esp+4);
        MEM_WRITEF(esp+4,xmm1.f[0]);
        if(eax&&(ecx=MEM_READ32(eax+440))){
            eax=MEM_READ32(ecx);
            unsigned saved=g_esp,target=MEM_READ32(eax+172);
            PUSH32(esp,0x17a56f);RECOMP_ICALL_SAFE_AT(target,saved,0x17a569u);
            g_fp_stack[g_fp_top]=RECOMP_FP_PC(g_fp_stack[g_fp_top]*MEM_READF(esp+4));
            MEM_WRITEF(esp+4,(float)g_fp_stack[g_fp_top]);
            g_fp_top=(g_fp_top+1u)&7u;
            xmm1=XMM_SCALAR(MEM_READF(esp+4));
        }
        xmm0=XMM_SCALAR(MEM_READF(esi+60));xmm0.f[0]+=xmm1.f[0];MEM_WRITEF(esi+60,xmm0.f[0]);
        xmm0=XMM_SCALAR(MEM_READF(esi+56));xmm0.f[0]+=xmm1.f[0];MEM_WRITEF(esi+56,xmm0.f[0]);
        if(xmm0.f[0]>MEM_READF(esi+52)){
            ecx=MEM_READ32(esi+52);MEM_WRITE32(esi+56,ecx);
        }
    }
    esp+=8;
}
