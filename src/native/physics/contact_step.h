/* A contact may be swapped before and after the narrow-phase callback.
 * Do not sort pointers here. The two damage callbacks are directional and
 * consume different parameters for a traffic car. */
#define TD_CONTACT_CALL(id,ret) do { \
    g_ebp=g_seh_ebp=frame; \
    PUSH32(esp,ret); RECOMP_ABI_CALL(0x##id##u,sub_##id); \
} while(0)
static bool td_body_kind(unsigned type){
    return type<8 && ((1u<<type)&0xd7u)!=0;
}
static inline void td_swap_contact(CPUContext *_xr_cpu){
    MEM_WRITE32(esi+36,ebx);
    MEM_WRITE32(esi+40,edi);
}
static void td_contact_dispatch(CPUContext *_xr_cpu,uint32_t frame){
    SET_LO8(eax,LO8(edx));
    bool obstacle=td_body_kind(LO8(eax))&&LO8(ecx)==3;
    if(!obstacle){
        SET_LO8(eax,MEM_READ8(ebx));
        obstacle=td_body_kind(LO8(eax))&&LO8(edx)==3;
    }
    if(obstacle){
        if(LO8(edx)==3)td_swap_contact(_xr_cpu);
        eax=MEM_READ32(esi+36);
        SET_LO8(eax,MEM_READ8(eax));
        if(LO8(eax)<3||LO8(eax)==4){
            eax=MEM_READ32(frame+8);
            PUSH32(esp,esi);PUSH32(esp,eax);
            TD_CONTACT_CALL(00112E70,0x111d7c);
        }else{
            ecx=MEM_READ32(frame+8);
            PUSH32(esp,esi);PUSH32(esp,ecx);
            TD_CONTACT_CALL(001135E0,0x111d8b);
        }
        return;
    }
    SET_LO8(eax,MEM_READ8(edi));
    if(LO8(eax)<3){
        SET_LO8(eax,MEM_READ8(ebx));
        if(LO8(eax)<3){
            edx=MEM_READ32(edi+12);
            SET_LO8(eax,MEM_READ8(edx+0x210));
            if(!LO8(eax)){
                eax=MEM_READ32(ebx+12);
                SET_LO8(ecx,MEM_READ8(eax+0x210));
                if(!LO8(ecx)){
                    PUSH32(esp,esi);
                    TD_CONTACT_CALL(001121F0,0x111dcc);
                    return;
                }
            }
            ecx=MEM_READ32(ebx+12);
            SET_LO8(eax,MEM_READ8(ecx+0x210));
            if(!LO8(eax))td_swap_contact(_xr_cpu);
            edx=MEM_READ32(frame+8);
            PUSH32(esp,esi);PUSH32(esp,edx);
            TD_CONTACT_CALL(00113960,0x111e53);
            return;
        }
    }
    eax=edi; TD_CONTACT_CALL(0010FB20,0x111df2);
    bool fixed=LO8(eax)&&MEM_READ8(ebx)==5;
    if(!fixed){
        eax=ebx; TD_CONTACT_CALL(0010FB20,0x111e02);
        fixed=LO8(eax)&&MEM_READ8(edi)==5;
    }
    if(fixed){
        if(MEM_READ8(edi)==5)td_swap_contact(_xr_cpu);
        eax=MEM_READ32(frame+8);
        PUSH32(esp,esi);PUSH32(esp,eax);
        TD_CONTACT_CALL(00113890,0x111e20);
        return;
    }
    eax=edi; TD_CONTACT_CALL(0010FB20,0x111e29);
    if(!LO8(eax))return;
    eax=ebx; TD_CONTACT_CALL(0010FB20,0x111e34);
    if(!LO8(eax))return;
    eax=ebx; TD_CONTACT_CALL(0010C550,0x111e3f);
    if(LO8(eax))td_swap_contact(_xr_cpu);
    ecx=MEM_READ32(frame+8);
    PUSH32(esp,esi);PUSH32(esp,ecx);
    TD_CONTACT_CALL(00113960,0x111e53);
}

static void td_contact_damage(CPUContext *_xr_cpu,uint32_t frame){
    edi=MEM_READ32(esi+36);
    SET_LO8(eax,MEM_READ8(edi));
    if(LO8(eax)>2 && LO8(eax)!=4)return;
    ebx=MEM_READ32(esi+40);
    eax=ebx; TD_CONTACT_CALL(0010FB50,0x111e81);
    if(!LO8(eax))return;
    edx=MEM_READ32(edi+12);
    SET_LO8(eax,MEM_READ8(edx+0x210));
    if(!LO8(eax))return;
    eax=MEM_READ32(ebx+12);
    SET_LO8(ecx,MEM_READ8(eax+0x210));
    if(!LO8(ecx))return;
    eax=0x4a71a0;
    TD_CONTACT_CALL(00017310,0x111eb5);
    MEM_WRITE8(esp+19,LO8(eax));
    if(LO8(eax)){
        ecx=MEM_READ32(0x4d5370);
        ecx=MEM_READ32(ecx+0x1b8);
        edx=MEM_READ32(ecx);
        uint32_t saved=esp,target=MEM_READ32(edx+0xa8);
        PUSH32(esp,0x111ed1);
        RECOMP_ICALL_SAFE_AT(target,saved,0x111ecb);
        MEM_WRITE8(esp+18,LO8(eax));
    }else MEM_WRITE8(esp+18,0);
    eax=MEM_READ32(esi+40);
    eax=MEM_READ32(eax+4);
    edi=MEM_READ32(esi+36);
    ecx=MEM_READ32(edi+4);
    xmm0=XMM_MEM(eax+48);
    xmm1=td_vec_SUB(XMM_MEM(ecx+48),xmm0);
    eax=esp+48;
    XMM_STORE(esp+48,xmm1);
    TD_CONTACT_CALL(00011640,0x111f01);
    ebx=MEM_READ32(edi+12);
    eax=MEM_READ32(esi+36);
    bool traffic=MEM_READ8(eax)==4;
    edx=MEM_READ32(ebx+0xcc0);
    edi=MEM_READ32(ebx+0xcc4);
    MEM_WRITE32(esp+28,edx);
    if(traffic){
        eax=MEM_READ8(ebx+0x242a);
        ecx=MEM_READ32(eax*8+0x647b70);
        edx=MEM_READ32(eax*8+0x647b74);
        eax=MEM_READ32(ebx+0x2420);
        MEM_WRITE32(esp+20,eax);
        eax=MEM_READ32(esi+40);
        MEM_WRITE32(esp+40,ecx);MEM_WRITE32(esp+44,edx);
        TD_CONTACT_CALL(0010C550,0x111f4b);
        bool passenger=LO8(eax)!=0;
        if(passenger){eax=MEM_READ32(esi+40);ecx=MEM_READ32(eax+12);}
        SET_LO8(eax,MEM_READ8(esp+19));
        PUSH32(esp,passenger?ecx:0);
        PUSH32(esp,edi); ecx=ebx;
        TD_CONTACT_CALL(00112170,passenger?0x111f62:0x111f72);
    }else{
        edx=MEM_READ32(ebx+0x13f4);
        eax=MEM_READ32(edx+0x1970);ecx=MEM_READ32(edx+0x1974);
        MEM_WRITE32(esp+40,eax);MEM_WRITE32(esp+44,ecx);MEM_WRITE32(esp+20,1);
    }
    SET_LO8(eax,MEM_READ8(esp+18));
    if(LO8(eax)){
        xmm0=XMM_SCALAR(MEM_READF(edi+0x370));
        MEM_WRITEF(esp+32,xmm0.f[0]);
    }
    edx=MEM_READ32(esi+32);ecx=MEM_READ32(esi+36);
    PUSH32(esp,0);PUSH32(esp,edx);
    edx=(uint32_t)(int32_t)MEM_READS8(ecx);ecx=MEM_READ32(esp+48);
    eax=esp+56;PUSH32(esp,eax);
    eax=MEM_READ32(esp+56);
    PUSH32(esp,esi);PUSH32(esp,0);PUSH32(esp,edx);
    edx=MEM_READ32(esp+52);
    PUSH32(esp,eax);PUSH32(esp,ecx);
    ecx=MEM_READ32(esp+52);
    PUSH32(esp,edx);PUSH32(esp,ebx);
    eax=edi+0x300;PUSH32(esp,eax);eax=edi;
    TD_CONTACT_CALL(0012FA40,0x111fe3);
    SET_LO8(eax,MEM_READ8(esp+18));
    if(LO8(eax)){
        xmm0=XMM_SCALAR(MEM_READF(edi+0x370));
        xmm0.f[0]-=MEM_READF(esp+32);xmm1=XMM_ZERO();
        MEM_WRITEF(esp+36,xmm0.f[0]);
        if(0.0f>xmm0.f[0])MEM_WRITEF(esp+36,0.0f);
    }
    eax=MEM_READ32(esi+40);edi=MEM_READ32(eax+12);
    ecx=MEM_READ32(edi+0xcc4);edx=MEM_READ32(edi+0xcc0);
    MEM_WRITE32(esp+24,ecx);traffic=MEM_READ8(eax)==4;
    MEM_WRITE32(esp+28,edx);
    if(traffic){
        eax=MEM_READ8(edi+0x242a);
        ecx=MEM_READ32(eax*8+0x647b70);edx=MEM_READ32(eax*8+0x647b74);
        eax=MEM_READ32(edi+0x2420);
        MEM_WRITE32(esp+20,eax);
        eax=MEM_READ32(esi+36);
        MEM_WRITE32(esp+40,ecx);MEM_WRITE32(esp+44,edx);
        TD_CONTACT_CALL(0010C550,0x11205b);
        if(LO8(eax)){
            eax=MEM_READ32(esi+36);ecx=MEM_READ32(eax+12);edx=MEM_READ32(esp+24);
            SET_LO8(eax,MEM_READ8(esp+19));
            PUSH32(esp,ecx);PUSH32(esp,edx);ecx=edi;
            TD_CONTACT_CALL(00112170,0x112076);
        }else{
            eax=MEM_READ32(esp+24);PUSH32(esp,0);PUSH32(esp,eax);
            SET_LO8(eax,MEM_READ8(esp+27));ecx=edi;
            TD_CONTACT_CALL(00112170,0x11208a);
        }
    }else{
        ecx=MEM_READ32(edi+0x13f4);
        edx=MEM_READ32(ecx+0x1970);eax=MEM_READ32(ecx+0x1974);
        MEM_WRITE32(esp+40,edx);MEM_WRITE32(esp+44,eax);MEM_WRITE32(esp+20,1);
    }
    SET_LO8(eax,MEM_READ8(esp+18));
    if(LO8(eax)){
        ecx=MEM_READ32(esp+24);xmm0=XMM_SCALAR(MEM_READF(ecx+0x370));
        MEM_WRITEF(esp+32,xmm0.f[0]);
    }
    edx=MEM_READ32(esi+32);
    PUSH32(esp,0);PUSH32(esp,edx);eax=esp+56;PUSH32(esp,eax);
    eax=esp+76;
    TD_CONTACT_CALL(00011570,0x1120dc);
    ecx=MEM_READ32(esi+40);
    edx=(uint32_t)(int32_t)MEM_READS8(ecx);ecx=MEM_READ32(esp+48);
    PUSH32(esp,eax);eax=MEM_READ32(esp+56);
    PUSH32(esp,esi);PUSH32(esp,0);PUSH32(esp,edx);
    edx=MEM_READ32(esp+52);PUSH32(esp,eax);
    eax=MEM_READ32(esp+52);PUSH32(esp,ecx);PUSH32(esp,edx);
    ecx=eax+0x300;PUSH32(esp,edi);PUSH32(esp,ecx);
    ecx=MEM_READ32(esp+64);
    TD_CONTACT_CALL(0012FA40,0x11210b);
    SET_LO8(eax,MEM_READ8(esp+18));
    if(LO8(eax)){
        edx=MEM_READ32(esp+24);
        xmm0=XMM_SCALAR(MEM_READF(edx+0x370));
        xmm0.f[0]-=MEM_READF(esp+32);
        xmm1=XMM_ZERO(); MEM_WRITEF(esp+32,xmm0.f[0]);
        if(0.0f>xmm0.f[0])MEM_WRITEF(esp+32,0.0f);
        eax=MEM_READ32(esp+32);ecx=MEM_READ32(esp+36);
        PUSH32(esp,edi);PUSH32(esp,eax);PUSH32(esp,ecx);
        ecx=ebx;eax=0x739c60;
        TD_CONTACT_CALL(0017DD20,0x112150);
    }
    PUSH32(esp,esi);esi=0x64ace8;
    TD_CONTACT_CALL(0010E690,0x11215b);
}
void sub_00111CD0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    uint32_t frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-0x44;
    PUSH32(esp,ebx);PUSH32(esp,esi);
    esi=eax;
    xmm0=XMM_ZERO();
    XMM_STORE(esi,xmm0);XMM_STORE(esi+16,xmm0);
    PUSH32(esp,edi);
    edi=MEM_READ32(esi+36);
    MEM_WRITE8(esi+44,0);MEM_WRITEF(esi+32,xmm0.f[0]);MEM_WRITE8(esi+45,0);
    SET_LO8(edx,MEM_READ8(edi));
    if(LO8(edx)!=8){
        ebx=MEM_READ32(esi+40);
        SET_LO8(ecx,MEM_READ8(ebx));
        if(LO8(ecx)!=8){
            td_contact_dispatch(_xr_cpu,frame);
            SET_LO8(eax,MEM_READ8(esi+44));
            if(LO8(eax))td_contact_damage(_xr_cpu,frame);
        }
    }
    POP32(esp,edi);POP32(esp,esi);POP32(esp,ebx);
    esp=frame;POP32(esp,frame);esp+=8;
}
#undef TD_CONTACT_CALL
