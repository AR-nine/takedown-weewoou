/* Included once by the HLE and by the isolated differential fixture.
 * The six body pools have different strides and vtable conventions.
 * Virtual integrations, allocator-owned sorting and effect callbacks stay
 * guest-owned: their target and list counts may change during a tick. */
#define TD_STEP_CALL(id,ret) do { \
    PUSH32(esp,ret); RECOMP_ABI_CALL(0x##id##u,sub_##id); \
} while(0)

/* Keep binary32 products and the guest's (x+y)+z reduction order. */
TD_NATIVE_ENTRY(00114E60){
    PUSH32(esp,g_ebp);
    uint32_t frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-24;
    ecx=MEM_READ32(0x73a19c);
    PUSH32(esp,ebx);
    PUSH32(esp,edi);
    if((int32_t)ecx>0){
        xmm2=XMM_SCALAR(MEM_READF(0x3b1904));
        edx=esi+0x74; edi=0; eax=esi+0x60;
        MEM_WRITE32(esp+20,edx);
        MEM_WRITE32(esp+24,ecx);
        do {
            MEM_WRITE8(eax,0);
            edx=MEM_READ32(esi+0xe6c8c);
            ecx=0;
            if((int32_t)edx>0){
                ebx=esi+0xe6b80;
                do {
                    edx=MEM_READ32(ebx);
                    edx=MEM_READ32(edx+0x204);
                    xmm1=XMM_MEM(edx+48);
                    edx=MEM_READ32(esp+20);
                    edx=MEM_READ32(edx);
                    RecompXmm dist=td_vec_SUB(XMM_MEM(edx+48),xmm1);
                    xmm0=td_dot_product_lanes(dist,dist);
                    xmm1=XMM_SHUFFLE(xmm0,xmm0,0x39);
                    xmm3=XMM_SHUFFLE(xmm1,xmm1,0x39);
                    /* Keep the ordered binary32 sum live across the guest
                     * spill. The probe frame belongs to ordinary stack RAM. */
                    float square=(xmm0.f[0]+xmm0.f[1])+xmm0.f[2];
                    xmm0.f[0]=square;
                    edx=esp+28;
                    MEM_WRITEF(edx,square);
                    if(xmm2.f[0]>(edx>=4096&&edx<=XR_KERNEL_DATA_BASE-4?square:MEM_READF(edx))){
                        SET_LO8(edx,MEM_READ8(eax));
                        if(LO8(edx)<16){
                            edx=LO8(edx)+edi;
                            MEM_WRITE8(esi+edx,LO8(ecx));
                            MEM_WRITE8(eax,MEM_READ8(eax)+1);
                        }
                    }
                    edx=MEM_READ32(esi+0xe6c8c);
                    ecx++; ebx+=4;
                }while((int32_t)ecx<(int32_t)edx);
            }
            MEM_WRITE32(esp+20,MEM_READ32(esp+20)+48);
            ecx=MEM_READ32(esp+24)-1;
            edi+=16; eax++;
            MEM_WRITE32(esp+24,ecx);
        }while(ecx);
    }
    POP32(esp,edi);
    POP32(esp,ebx);
    esp=frame;
    POP32(esp,frame);
    esp+=4;
}

/* Broad phase, active endpoints in signed 16-bit index order. */
static inline void td_step_pair(CPUContext *_xr_cpu,uint32_t manager){
    edx=MEM_READ32(esp+36);
    SET_LO16(eax,MEM_READ16(edx));
    ecx=MEM_READ32(esp+24);
    SET_LO16(ecx,MEM_READ16(esp+ecx*2+52));
    ebx=SX16(LO16(eax));
    eax=SX16(LO16(ecx));
    MEM_WRITE32(esp+44,eax);
    edx=manager+ebx*48;
    eax=manager+eax*48;
    xmm0=XMM_SCALAR(MEM_READF(edx+0x98));
    float low=MEM_READF(eax+0x88);
    MEM_WRITE32(esp+48,edx);
    MEM_WRITE32(esp+40,eax);
    if(!(xmm0.f[0]>low))return;
    ecx=eax;
    xmm0=XMM_SCALAR(MEM_READF(ecx+0x98));
    if(!(xmm0.f[0]>MEM_READF(edx+0x88)))return;
    esi=eax+0x70; edi=edx+0x70;
    TD_STEP_CALL(00114610,0x110c4e);
    if(!LO8(eax))return;
    eax=MEM_READ32(esp+48); ecx=MEM_READ32(esp+40);
    xmm0=XMM_SCALAR(MEM_READF(eax+0x94));
    if(!(xmm0.f[0]>MEM_READF(ecx+0x84)))return;
    xmm0=XMM_SCALAR(MEM_READF(ecx+0x94));
    if(!(xmm0.f[0]>MEM_READF(eax+0x84)))return;
    if((int32_t)MEM_READ32(manager+0xe9c90)>=256)return;
    esi=MEM_READ32(esp+44);
    PUSH32(esp,esi); PUSH32(esp,ebx);
    PUSH32(esp,0x110c97);TD_NATIVE_CALL(00011510);
    ecx=manager+0x70+eax*48;
    eax=MEM_READ32(manager+0xe9c90);
    edx=eax*48;
    PUSH32(esp,esi); PUSH32(esp,ebx);
    MEM_WRITE32(manager+0xe6cb8+edx,ecx);
    PUSH32(esp,0x110cbb);TD_NATIVE_CALL(000114E0);
    ecx=manager+0x70+eax*48;
    eax=MEM_READ32(manager+0xe9c90);
    edx=eax*48;
    MEM_WRITE32(manager+0xe6cb4+edx,ecx);
    eax=MEM_READ32(manager+0xe9c90)+1;
    esp+=16;
    MEM_WRITE32(manager+0xe9c90,eax);
}

static void td_step_sweep(CPUContext *_xr_cpu,uint32_t manager){
    ecx=manager+0xe5f4;
    MEM_WRITE32(esp+32,~0u);
    MEM_WRITE32(esp+36,ecx);
    do{
        edx=MEM_READ32(esp+36);
        SET_LO8(eax,MEM_READ8(edx+2));
        if(LO8(eax)){
            eax=MEM_READ32(esp+28);
            MEM_WRITE32(esp+24,0);
            if((int32_t)eax>0){
                do{
                    td_step_pair(_xr_cpu,manager);
                    eax=MEM_READ32(esp+24)+1;
                    ecx=MEM_READ32(esp+28);
                    MEM_WRITE32(esp+24,eax);
                }while((int32_t)eax<(int32_t)ecx);
            }
            eax=MEM_READ32(esp+36);
            SET_LO16(ecx,MEM_READ16(eax));
            eax=MEM_READ32(esp+28);
            MEM_WRITE16(esp+52+eax*2,LO16(ecx));
            MEM_WRITE32(esp+28,eax+1);
            eax=MEM_READ32(esp+32)+1;
        }else{
            ecx=MEM_READ32(esp+28); eax=0;
            if((int32_t)ecx>0){
                SET_LO16(edx,MEM_READ16(edx));
                while((int32_t)eax<(int32_t)ecx && MEM_READ16(esp+52+eax*2)!=LO16(edx))eax++;
            }
            edx=MEM_READ32(esp+32);
            if((int32_t)eax<(int32_t)edx){
                ecx=edx-eax; edi=esp+52+eax*2; esi=edi+2;
                xr_recomp_rep_move(2);
                ecx=MEM_READ32(esp+28);
            }
            eax=MEM_READ32(esp+32)-1;
            ecx--;
            MEM_WRITE32(esp+28,ecx);
        }
        edx=MEM_READ32(esp+36);
        ecx=MEM_READ32(manager+0x1cb74);
        MEM_WRITE32(esp+32,eax);
        eax=MEM_READ32(esp+20)+1;
        edx+=8;
        MEM_WRITE32(esp+20,eax);
        MEM_WRITE32(esp+36,edx);
    }while((int32_t)eax<(int32_t)ecx);
}

static void td_step_pool(CPUContext *_xr_cpu,uint32_t manager){
    static const uint32_t start[]={0x1cb80,0x26120,0x2cca0};
    static const uint32_t stride[]={0x4ad0,0x1580,0x1560};
    static const uint32_t sites[]={0x110ee7,0x110f15,0x110f45};
    for(unsigned n=0;n<3;n++){
        ecx=MEM_READ32(manager+0xe6c80+4*n);
        eax=0;
        if((int32_t)ecx>0){
            /* Fixed pools end before the external pointer table. No
             * callback runs while clearing them, so only reread counts
             * on the alias-capable path. Retain the final register image. */
            unsigned first=start[n]+0x1353;
            unsigned end=n==2?0xe6b80:start[n+1];
            unsigned count=ecx,delta=stride[n];
            ecx=manager+first;
            if(manager>=4096 && manager<=XR_KERNEL_DATA_BASE-0xe6c90 &&
               count<=1+(end-first-1)/delta){
                edx=count;
                do{
                    MEM_WRITE8(ecx,0);
                    eax++;ecx+=delta;
                }while(eax<count);
            }else do{
                MEM_WRITE8(ecx,0);
                edx=MEM_READ32(manager+0xe6c80+4*n);
                eax++;ecx+=delta;
            }while((int32_t)eax<(int32_t)edx);
        }
    }
    ecx=MEM_READ32(manager+0xe6c8c);
    eax=0;
    if((int32_t)ecx>0){
        ecx=manager+0xe6b80;
        do{
            edx=MEM_READ32(ecx);
            MEM_WRITE8(edx+0x1353,0);
            edx=MEM_READ32(manager+0xe6c8c);
            eax++;ecx+=4;
        }while((int32_t)eax<(int32_t)edx);
    }
    esi=manager;
    PUSH32(esp,0x110ebe);
    TD_NATIVE_CALL(00114E60);
    ebx=MEM_READ32(esp+0x23c);
    PUSH32(esp,ebx);PUSH32(esp,0x64ace8);
    TD_STEP_CALL(0010D1C0,0x110ed0);
    for(unsigned n=0;n<3;n++){
        eax=MEM_READ32(manager+0xe6c80+4*n);
        edi=0;
        if((int32_t)eax>0){
            esi=manager+start[n];
            do {
                if(n==1)edx=MEM_READ32(esi);
                else eax=MEM_READ32(esi);
                uint32_t saved=esp;
                PUSH32(esp,ebx); ecx=esi;
                uint32_t target=MEM_READ32(n==1?edx:eax);
                PUSH32(esp,sites[n]+2);
                RECOMP_ICALL_SAFE_AT(target,saved,sites[n]);
                eax=MEM_READ32(manager+0xe6c80+4*n);
                edi++; esi+=stride[n];
            }while((int32_t)edi<(int32_t)eax);
        }
    }
    eax=MEM_READ32(manager+0xe6c8c);
    esi=0;
    if((int32_t)eax>0){
        edi=manager+0xe6b80;
        do{
            ecx=MEM_READ32(edi); edx=MEM_READ32(ecx);
            uint32_t saved=esp;
            PUSH32(esp,ebx);
            uint32_t target=MEM_READ32(edx);
            PUSH32(esp,0x110f77);
            RECOMP_ICALL_SAFE_AT(target,saved,0x110f75);
            eax=MEM_READ32(manager+0xe6c8c);
            esi++; edi+=4;
        }while((int32_t)esi<(int32_t)eax);
    }
    eax=manager+0xc4380;
    esi=1; edi=0;
    MEM_WRITE32(esp+24,eax);
    MEM_WRITE32(esp+20,32);
    do{
        eax=MEM_READ32(manager+0xe9ca0)&esi;
        ecx=MEM_READ32(manager+0xe9ca4)&edi;
        eax|=ecx;
        if(eax){
            ecx=MEM_READ32(esp+24); edx=MEM_READ32(ecx);
            uint32_t saved=esp;
            PUSH32(esp,ebx);
            uint32_t target=MEM_READ32(edx);
            PUSH32(esp,0x110fbd);
            RECOMP_ICALL_SAFE_AT(target,saved,0x110fbb);
        }
        ecx=MEM_READ32(esp+24)+0x780;
        eax=MEM_READ32(esp+20)-1;
        edi=(edi<<1)|(esi>>31); esi<<=1;
        MEM_WRITE32(esp+24,ecx);
        MEM_WRITE32(esp+20,eax);
    }while(eax);
    esi=1;edi=0;ebx=manager+0xd3380;
    MEM_WRITE32(esp+20,64);
    do{
        eax=MEM_READ32(manager+0xe9c98)&esi;
        ecx=MEM_READ32(manager+0xe9c9c)&edi;
        eax|=ecx;
        if(eax){
            ecx=MEM_READ32(esp+0x23c); eax=MEM_READ32(ebx);
            uint32_t saved=esp;
            PUSH32(esp,ecx);ecx=ebx;
            uint32_t target=MEM_READ32(eax);
            PUSH32(esp,0x111013);
            RECOMP_ICALL_SAFE_AT(target,saved,0x111011);
        }
        eax=MEM_READ32(esp+20)-1;
        edi=(edi<<1)|(esi>>31); esi<<=1; ebx+=0x4e0;
        MEM_WRITE32(esp+20,eax);
    }while(eax);
}

TD_NATIVE_ENTRY(00110AF0){
    esp-=0x224;
    PUSH32(esp,ebx); PUSH32(esp,g_seh_ebp);
    uint32_t manager=MEM_READ32(esp+0x230);
    ecx=MEM_READ32(manager+0x1cb70);
    PUSH32(esp,esi);PUSH32(esp,edi);
    edi=esi=0;
    MEM_WRITE32(esp+28,0);
    eax=manager+0x70;
    while((int32_t)esi<(int32_t)ecx){
        if(MEM_READ8(eax)!=5)TD_STEP_CALL(00114270,0x110b20);
        ecx=MEM_READ32(manager+0x1cb70);
        eax+=48; esi++;
    }
    eax=MEM_READ32(manager+0x1cb74);edx=0;
    if((int32_t)eax>0){
        eax=manager+0xe5f0;
        do{
            ecx=(uint32_t)(int32_t)MEM_READS16(eax+4);
            SET_LO8(ebx,MEM_READ8(eax+6));
            ecx=MEM_READ32(manager+0x70+ecx*48+(LO8(ebx)?16:32));
            MEM_WRITE32(eax,ecx);
            ecx=MEM_READ32(manager+0x1cb74);
            edx++;eax+=8;
        }while((int32_t)edx<(int32_t)ecx);
    }
    edx=MEM_READ32(manager+0x1cb74);
    PUSH32(esp,0x110ad0); PUSH32(esp,8); PUSH32(esp,edx);
    eax=manager+0xe5f0; PUSH32(esp,eax);
    PUSH32(esp,0x110b87);
    TD_NATIVE_CALL(002434C0);
    eax=MEM_READ32(manager+0x1cb74);
    esp+=16;
    MEM_WRITE32(manager+0xe9c90,edi);
    MEM_WRITE32(esp+20,edi);
    if((int32_t)eax>(int32_t)edi)td_step_sweep(_xr_cpu,manager);
    eax=MEM_READ32(manager+0x1cb70);
    edi=0;
    if((int32_t)eax>0){
        esi=manager+0x70;
        do{
            SET_LO8(eax,MEM_READ8(esi));
            unsigned kind=LO8(eax);
            if(kind<8 && ((1u<<kind)&0xd7u)){
                ecx=MEM_READ32(esi+12);
                SET_LO8(edx,MEM_READ8(ecx+0x20e));
                if(!LO8(edx)||kind==7){
                    SET_LO8(eax,MEM_READ8(esi+1));
                    if(!LO8(eax)){
                        edx=MEM_READ32(ecx);
                        uint32_t saved=esp,target=MEM_READ32(edx+16);
                        PUSH32(esp,0x110dc7);
                        RECOMP_ICALL_SAFE_AT(target,saved,0x110dc4);
                    }
                }
                eax=MEM_READ32(esi+12);
                MEM_WRITE8(eax+0x211,0);
            }
            eax=MEM_READ32(manager+0x1cb70);
            edi++;esi+=48;
        }while((int32_t)edi<(int32_t)eax);
    }
    eax=MEM_READ32(manager+0xe9c90);esi=0;
    if((int32_t)eax>0){
        edi=manager+0xe6c90;
        do{
            PUSH32(esp,manager); eax=edi;
            PUSH32(esp,0x110df9);TD_TIMED(1,TD_NATIVE_CALL(00111CD0));
            eax=MEM_READ32(manager+0xe9c90);
            esi++;edi+=48;
        }while((int32_t)esi<(int32_t)eax);
    }
    td_step_pool(_xr_cpu,manager);
    eax=MEM_READ32(0x73a19c); edi=0;
    if((int32_t)eax>0){
        manager+=0x7c;
        do{
            esi=MEM_READ32(manager);
            SET_LO8(eax,MEM_READ8(esi+0x212));
            if(LO8(eax)&&MEM_READ32(esi+0x198)==1)
                SET_LO8(eax,MEM_READ8(esi+0x210));
            else goto no_effect;
            if(LO8(eax)){
                ecx=MEM_READ32(esi+0x13f4);
                eax=MEM_READ32(ecx+0x1920);
                xmm0=XMM_SCALAR(MEM_READF(esi+0x194));
                MEM_WRITEF(esp+44,xmm0.f[0]);
                edx=0;
                if(eax<=3){
                    unsigned label=MEM_READ32(eax*4+0x111124);
                    if(label==0x111092)edx=2;
                    else if(label==0x111099)edx=1;
                    else if(label!=0x1110a0){g_seh_ebp=manager;RECOMP_ITAIL(label);return;}
                }
                ebx=MEM_READ32(esp+44);eax=MEM_READ32(esi+0xcc4);
                PUSH32(esp,0);PUSH32(esp,ebx);
                ebx=esi+0x170;PUSH32(esp,ebx);
                ebx=esi+0x160;PUSH32(esp,ebx);
                PUSH32(esp,1);PUSH32(esp,edx);
                edx=MEM_READ32(ecx+0x1974);
                ecx=MEM_READ32(ecx+0x1970);PUSH32(esp,edx);
                edx=MEM_READ32(esi+0xcc0);
                PUSH32(esp,ecx);PUSH32(esp,edx);
                ecx=eax+0x300;PUSH32(esp,esi);PUSH32(esp,ecx);ecx=12;
                TD_STEP_CALL(0012FA40,0x1110e7);
                edx=MEM_READ32(esi+0xcc4);
                MEM_WRITE8(edx+0x344,1);
            }else{
no_effect:
                eax=MEM_READ32(esi+0xcc4);
                MEM_WRITE8(eax+0x344,0);
            }
            eax=MEM_READ32(0x73a19c);
            edi++;manager+=48;
        }while((int32_t)edi<(int32_t)eax);
    }
    POP32(esp,edi);POP32(esp,esi);
    POP32(esp,manager);POP32(esp,ebx);
    esp+=0x230;
}
#undef TD_STEP_CALL
