/* Race traffic dispatcher. Preserve lane and route order, including the
 * 31 usable bits of the final occupancy word. Do not retain pointers into
 * the engine across route, vehicle or camera callbacks. */
#define TD_ROUTE_CALL(id,ret) do { \
    g_ebp=g_seh_ebp=frame; \
    PUSH32(esp,ret);RECOMP_ABI_CALL(0x##id##u,sub_##id); \
} while(0)
static void td_traffic_retire(CPUContext *_xr_cpu){
    eax=MEM_READ32(ebx+0x36370);
    if(eax==edi)return;
    edx=MEM_READ8(ebx+0x36398);
    for(;;){
        SET_LO8(ecx,0);
        uint32_t countdown=ebx+edx+0x36378;
        uint8_t remaining=(uint8_t)(MEM_READ8(countdown)-1);
        MEM_WRITE8(countdown,remaining);
        if(!(countdown>=4096&&countdown<XR_KERNEL_DATA_BASE?
             remaining:MEM_READ8(countdown))){
            ecx=MEM_READ32(ebx+0x36370);
            ecx=MEM_READ32(ecx+0x108);
            MEM_WRITE32(ebx+0x36370,ecx);
            if(ecx==edi)MEM_WRITE32(ebx+0x36374,edi);
            MEM_WRITE32(eax+0x108,edi);
            SET_LO8(ecx,MEM_READ8(ebx+0x36398)+1);
            MEM_WRITE8(ebx+0x36398,LO8(ecx));
            if(LO8(ecx)>=32)MEM_WRITE8(ebx+0x36398,0);
            if(MEM_READ32(ebx+0x36364)==edi){
                MEM_WRITE32(ebx+0x36364,eax);
                MEM_WRITE32(ebx+0x36368,eax);
                MEM_WRITE32(eax+0x108,edi);
            }else{
                ecx=MEM_READ32(ebx+0x36368);
                MEM_WRITE32(ecx+0x108,eax);
                MEM_WRITE32(eax+0x108,edi);
                MEM_WRITE32(ebx+0x36368,eax);
            }
            MEM_WRITE8(ebx+0x363ac,MEM_READ8(ebx+0x363ac)-1);
            SET_LO8(ecx,1);
        }
        esi=MEM_READ32(ebx+0x36370);
        if(esi==edi||eax==MEM_READ32(ebx+0x36374))return;
        if(LO8(ecx)){
            eax=esi;
            edx=MEM_READ8(ebx+0x36398);
        }else{
            eax=MEM_READ32(eax+0x108);
            edx=(edx+1)&31u;
        }
    }
}
static void td_traffic_camera(CPUContext *_xr_cpu,uint32_t frame){
    SET_LO8(eax,MEM_READ8(ebx+0x363b9));
    if(LO8(eax)){
        xmm0=XMM_ZERO();
        edx=esp+40;
        MEM_WRITEF(esp+36,xmm0.f[0]);
        MEM_WRITE32(esp+44,2);
        MEM_WRITE32(esp+28,edx);
        edi=esp+48;
        esi=0x73a1d0;
        do{
            eax=MEM_READ32(esi);ecx=esi;
            MEM_WRITE32(edi,esi);
            uint32_t saved=esp,target=MEM_READ32(eax+24);
            PUSH32(esp,0x1a2229);
            RECOMP_ICALL_SAFE_AT(target,saved,0x1a2226);
            ecx=MEM_READ32(esp+28);
            xmm0=XMM_SCALAR(MEM_READF(esi+0x1358));
            MEM_WRITE16(ecx,LO16(eax));
            if(xmm0.f[0]>MEM_READF(esp+36)){
                MEM_WRITE32(esp+20,eax);
                SET_LO8(eax,MEM_READ8(esi+0x10e4)+1);
                MEM_WRITE8(esp+35,LO8(eax));
                MEM_WRITEF(esp+36,xmm0.f[0]);
            }
            ecx=MEM_READ32(esp+28)+2;
            esi+=0x27e0; edi+=4;
            MEM_WRITE32(esp+28,ecx);
        }while((int32_t)esi<0x73f190);
        SET_LO8(edx,MEM_READ8(esp+35));
    }else{
        edx=MEM_READ32(0x73a1d0); ecx=0x73a1d0;
        MEM_WRITE32(esp+44,1);
        uint32_t saved=esp,target=MEM_READ32(edx+24);
        PUSH32(esp,0x1a228d);
        RECOMP_ICALL_SAFE_AT(target,saved,0x1a228a);
        SET_LO8(edx,MEM_READ8(0x73b2b4));
        MEM_WRITE32(esp+20,eax);
        SET_LO8(edx,LO8(edx)+1);
        MEM_WRITE16(esp+40,LO16(eax));
    }
    SET_LO8(eax,MEM_READ8(ebx+0x363bd));
    xmm0=XMM_SCALAR(MEM_READF(0x60ea20));
    MEM_WRITEF(esp+28,xmm0.f[0]);
    if(LO8(eax)){
        eax=MEM_READ32(esp+28);
        PUSH32(esp,eax);PUSH32(esp,ebx);
        TD_ROUTE_CALL(001A3AE0,0x1a22c1);
        return;
    }
    SET_LO8(eax,MEM_READ8(ebx+0x363b7));
    if(LO8(eax)){
        xmm1=XMM_SCALAR(MEM_READF(ebx+0x363a0));
        if(!(xmm1.f[0]>MEM_READF(0x3b16e0)&&xmm0.f[0]>xmm1.f[0]))return;
    }else{
        SET_LO16(eax,MEM_READ16(ebx+0x363a4));
        SET_LO8(ecx,MEM_READ8(ebx+0x363a6));
        esi=LO16(eax);edi=LO8(ecx)+esi;
        if(!edi)return;
        edi=MEM_READ32(esp+20);
        if(LO16(edi)<LO16(eax))return;
        eax=MEM_READ32(ebx+0x36340)+esi;
        esi=LO16(edi);
        if((int32_t)esi>(int32_t)eax||LO8(edx)!=LO8(ecx))return;
    }
    MEM_WRITE8(ebx+0x363bd,1);
}

static void td_traffic_cars(CPUContext *_xr_cpu,uint32_t frame){
    eax=MEM_READ32(0x73a19c);
    MEM_WRITE32(esp+36,eax);MEM_WRITE32(esp+20,0);
    if((int32_t)eax>0){
        MEM_WRITE32(esp+24,0x64b38c);
        esi=esp+0x4b0;
        do{
            ecx=MEM_READ32(esp+20);
            ecx=MEM_READ32(ecx*4+0x73a1a8);
            edx=MEM_READ32(esp+24);
            eax=MEM_READ32(ecx+0x1920);
            edi=MEM_READ32(edx);xmm0=XMM_MEM(edi+0xb0);
            bool player=eax==0;
            if(player){
                SET_LO8(eax,MEM_READ8(ecx+0x18fd));
                MEM_WRITE8(esi+73,LO8(eax));
            }
            eax=MEM_READ32(ecx+80);
            edx=MEM_READ32(eax+0xe80);
            eax=MEM_READ32(eax+0xe88);
            if(!player)MEM_WRITE8(esi+72,0);
            XMM_STORE(esi+32,xmm0);
            MEM_WRITE32(esi+68,eax);
            if(player){
                SET_LO8(eax,MEM_READ8(0x752d80));
                MEM_WRITE8(esi+72,1);
            }
            MEM_WRITE32(esi+64,edx);
            if(!player)MEM_WRITE8(esi+73,0);
            if(player&&LO8(eax)){
                ecx=esp+80;PUSH32(esp,ecx);eax=0x4cfd90;
                TD_ROUTE_CALL(00013E50,0x1a23b0);
                for(unsigned row=0;row<4;row++){
                    xmm0=XMM_MEM(eax+row*16);XMM_STORE(esi-32+row*16,xmm0);
                }
                xmm0=XMM_MEM(0x4cfda0);
            }else{
                eax=esp+(player?48:64);
                xmm0=XMM_MEM(ecx+16);edx=MEM_READ32(ecx);
                XMM_STORE(esi-32,xmm0);
                xmm0=XMM_MEM(ecx+32);XMM_STORE(esi-16,xmm0);
                xmm0=XMM_MEM(ecx+48);XMM_STORE(esi,xmm0);
                xmm0=XMM_MEM(ecx+64);
                uint32_t saved=esp;
                PUSH32(esp,eax);
                XMM_STORE(esi+16,xmm0);
                uint32_t target=MEM_READ32(edx+20);
                PUSH32(esp,0x1a2427);
                RECOMP_ICALL_SAFE_AT(target,saved,0x1a2424);
                xmm0=XMM_MEM(eax);
            }
            eax=MEM_READ32(esp+20)+1;
            edi=MEM_READ32(esp+24);
            ecx=MEM_READ32(esp+36);
            XMM_STORE(esi+48,xmm0);
            edi+=48;esi+=0x70;
            MEM_WRITE32(esp+20,eax);MEM_WRITE32(esp+24,edi);
        }while((int32_t)eax<(int32_t)ecx);
    }
    ecx=MEM_READ32(esp+36);edx=0;
    if((int32_t)ecx>0){
        eax=ebx+0x36356;
        do{
            MEM_WRITE8(eax-6,0);MEM_WRITE8(eax,0);MEM_WRITE8(eax+6,0);
            eax++;
        }while(--ecx);
    }
}

/* Compact a sparse bitset in O(words + occupied slots). Guest RAM and
 * stack writes preserve the exact order of the low-to-high traversal. */
static void td_traffic_routes(CPUContext *_xr_cpu,uint32_t frame){
    esi=ebx+0x2a4d0;
    MEM_WRITE32(esp+20,edx);
    MEM_WRITE32(esp+24,edx);
    do{
        edi=MEM_READ16(esp+24);
        edi=MEM_READ32(ebx+edi*4+0x36300);
        MEM_WRITE32(esp+48,edi);
        edi=MEM_READ32(esp+20);
        unsigned count=(int32_t)edx<222?32:31;
        uint32_t bits=MEM_READ32(esp+48)&(count==32?~0u:0x7fffffffu);
        while(bits){
            unsigned i=__builtin_ctz(bits);
            MEM_WRITE32(esp+152+edi*4,esi+i*0x50);
            edi++;bits&=bits-1;
        }
        eax=count==32?0:0x80000000u;esi+=count*0x50;
        ecx=MEM_READ32(esp+24)+1;
        edx+=32;
        MEM_WRITE32(esp+20,edi);MEM_WRITE32(esp+24,ecx);
    }while((int32_t)edx<254);
    ecx=MEM_READ32(0x731f9c);
    esi=0;MEM_WRITE32(esp+48,ecx);
    if((int32_t)edi>0){
        do{
            ecx=MEM_READ32(esp+48);edi=MEM_READ32(esp+152+esi*4);
            edx=MEM_READ8(ebx+0x363b8);eax=MEM_READ8(ebx+0x363b7);
            PUSH32(esp,edx);PUSH32(esp,eax);PUSH32(esp,ecx);
            TD_ROUTE_CALL(0019F560,0x1a2513);
            eax=MEM_READ32(esp+20);esi++;
        }while((int32_t)esi<(int32_t)eax);
    }
    edi=MEM_READ32(esp+20);
    for(esi=0;(int32_t)esi<(int32_t)edi;esi++){
        eax=MEM_READ32(esp+152+esi*4);
        edx=MEM_READ8(ebx+0x363b8);
        PUSH32(esp,edx);
        TD_ROUTE_CALL(0019F1C0,0x1a2545);
    }
    for(esi=0;(int32_t)esi<(int32_t)edi;esi++){
        ecx=MEM_READ32(esp+152+esi*4);
        if(MEM_READ8(ecx+75)&1)TD_ROUTE_CALL(0019F3B0,0x1a2562);
    }
}
static void td_traffic_agents(CPUContext *_xr_cpu,uint32_t frame){
    eax=MEM_READ32(ebx+0x362e0);
    edi=0;MEM_WRITE32(esp+48,eax);
    SET_LO8(eax,MEM_READ8(ebx+0x363ab));
    esi=ebx+0x127d0;
    MEM_WRITE32(esp+24,edi);MEM_WRITE32(esp+20,edi);
    if(LO8(eax)){
        do{
            unsigned count=(int32_t)edi<222?32:31;
            edx=MEM_READ32(esp+48);
            unsigned bits=edx&(count==32?~0u:0x7fffffffu);
            while(bits){
                unsigned i=__builtin_ctz(bits);
                uint32_t index=MEM_READ32(esp+20);
                MEM_WRITE32(esp+152+index*4,esi+i*0x180);
                MEM_WRITE32(esp+20,index+1);
                bits&=bits-1;
            }
            if(edx&(1u<<(count-1)))edx=MEM_READ32(esp+20);
            esi+=count*0x180;
            eax=MEM_READ32(esp+24)+1;
            MEM_WRITE32(esp+24,eax);
            ecx=MEM_READ32(ebx+LO16(eax)*4+0x362e0);
            eax=MEM_READ8(ebx+0x363ab);
            edi+=32;MEM_WRITE32(esp+48,ecx);
        }while((int32_t)edi<(int32_t)eax);
    }
    eax=MEM_READ32(esp+20);edi=0;
    if((int32_t)eax>0){
        esi=MEM_READ32(esp+36);
        do{
            eax=MEM_READ32(esp+152+edi*4);
            PUSH32(esp,esi);edx=esp+0x494;
            PUSH32(esp,edx);
            TD_ROUTE_CALL(001A6B40,0x1a2615);
            eax=MEM_READ32(esp+20);edi++;
        }while((int32_t)edi<(int32_t)eax);
    }
    eax=MEM_READ32(esp+20);esi=0;
    while((int32_t)esi<(int32_t)eax){
        edi=MEM_READ32(esp+152+esi*4);
        eax=MEM_READ32(edi+0x10c);
        if(eax)TD_ROUTE_CALL(001A8640,0x1a2646);
        eax=MEM_READ32(esp+20);esi++;
    }
}

static void td_traffic_spawn(CPUContext *_xr_cpu,uint32_t frame){
    SET_LO8(eax,MEM_READ8(ebx+0x363b0));esi=0;
    if(LO8(eax)){
        edi=ebx+0x116ec;
        do{
            eax=MEM_READ32(esp+28);
            ecx=MEM_READ8(ebx+0x363ba);
            PUSH32(esp,eax);PUSH32(esp,ecx);
            TD_ROUTE_CALL(0019B890,0x1a2674);
            edx=MEM_READ8(ebx+0x363b0);esi++;edi+=32;
        }while((int32_t)esi<(int32_t)edx);
    }
    SET_LO8(eax,MEM_READ8(ebx+0x363af));edi=0;
    if(LO8(eax)){
        esi=ebx+0x117cc;
        do{
            eax=MEM_READ32(esp+28);PUSH32(esp,eax);
            TD_ROUTE_CALL(0019E6D0,0x1a269f);
            ecx=MEM_READ8(ebx+0x363af);edi++;esi+=24;
        }while((int32_t)edi<(int32_t)ecx);
    }
    SET_LO8(eax,MEM_READ8(ebx+0x363bd));
    if(LO8(eax))return;
    SET_LO8(eax,MEM_READ8(ebx+0x363b8));
    if(!LO8(eax))SET_LO8(eax,MEM_READ8(ebx+0x363b7));
    if(!LO8(eax)){
        edi=MEM_READ32(esp+44);
        for(esi=0;(int32_t)esi<(int32_t)edi;esi++){
            edx=MEM_READ32(esp+28);ecx=MEM_READ16(esp+40+esi*2);
            PUSH32(esp,esi);PUSH32(esp,edx);PUSH32(esp,ebx);
            TD_ROUTE_CALL(001A3110,0x1a26f1);
        }
        return;
    }
    SET_LO8(eax,MEM_READ8(ebx+0x363ad));
    MEM_WRITE32(esp+40,0);
    if(!LO8(eax))return;
    esi=ebx+4;
    do{
        eax=MEM_READ32(esp+44);edi=0;
        while((int32_t)edi<(int32_t)eax){
            ecx=MEM_READ32(esp+28);
            eax=MEM_READ8(ebx+0x363b7);PUSH32(esp,eax);
            SET_LO8(eax,MEM_READ8(ebx+0x363b8));
            PUSH32(esp,ecx);PUSH32(esp,0);PUSH32(esp,edi);
            TD_ROUTE_CALL(001A5880,0x1a273c);
            eax=MEM_READ32(esp+44);edi++;
        }
        eax=MEM_READ32(esp+40)+1;
        edx=MEM_READ8(ebx+0x363ad);
        esi+=0x118;MEM_WRITE32(esp+40,eax);
    }while((int32_t)eax<(int32_t)edx);
}
TD_NATIVE_ENTRY(001A20F0){
    PUSH32(esp,g_ebp);uint32_t frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-0x728;
    SET_LO8(eax,MEM_READ8(ebx+0x363bb));
    PUSH32(esp,esi);PUSH32(esp,edi);
    edi=0;
    if(LO8(eax)){
        td_traffic_retire(_xr_cpu);
        td_traffic_camera(_xr_cpu,frame);
        td_traffic_cars(_xr_cpu,frame);
        td_traffic_routes(_xr_cpu,frame);
        td_traffic_agents(_xr_cpu,frame);
        td_traffic_spawn(_xr_cpu,frame);
    }
    POP32(esp,edi);POP32(esp,esi);
    esp=frame;POP32(esp,frame);esp+=4;
}
#undef TD_ROUTE_CALL
