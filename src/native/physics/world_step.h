/* One race update. The two pause flags can change inside any callback.
 * The two effect lists are deliberately traversed after body integration,
 * before the pool retires vehicles. All counts are re-read after calls. */
#define TD_WORLD(id,ret) do { \
    PUSH32(esp,ret);RECOMP_ABI_CALL(0x##id##u,sub_##id); \
} while(0)
static inline bool td_world_held(CPUContext *_xr_cpu,uint32_t world){
    SET_LO8(eax,MEM_READ8(world+0x144331));
    if(!LO8(eax))SET_LO8(eax,MEM_READ8(world+0x144330));
    return LO8(eax)!=0;
}

static void td_world_emitters(CPUContext *_xr_cpu,uint32_t world){
    esi=0x5a9a00;
    TD_WORLD(0017F290,0x1aa869);
    eax=MEM_READ32(world+0x12b79c);
    edi=0;
    if((int32_t)eax>0){
        ebx=world+0x3c98c;
        do{
            esi=MEM_READ32(ebx); PUSH32(esp,0x5a9a00);
            TD_WORLD(001803C0,0x1aa88c);
            eax=MEM_READ32(world+0x12b79c);
            edi++;ebx+=48;
        }while((int32_t)edi<(int32_t)eax);
    }
    eax=MEM_READ32(world+0x12359c);
    edi=0;
    if((int32_t)eax>0){
        ebx=world+0x123490;
        do{
            esi=MEM_READ32(ebx);eax=0x5a9a00;
            TD_WORLD(00180520,0x1aa8bc);
            eax=MEM_READ32(world+0x12359c);
            edi++;ebx+=4;
        }while((int32_t)edi<(int32_t)eax);
    }
    PUSH32(esp,0x5a9a00);TD_WORLD(001839E0,0x1aa8d4);
    esi=0x5a9a00; TD_WORLD(0017F360,0x1aa8de);
    eax=MEM_READ32(world+28);PUSH32(esp,eax);
    eax=world+0x128d10;TD_WORLD(00164FB0,0x1aa8ed);
    ecx=MEM_READ32(world+28);PUSH32(esp,ecx);
    eax=world+0x129d60;TD_WORLD(00164FB0,0x1aa8fc);
    TD_WORLD(0017AAC0,0x1aa901);
}
void sub_001AA720(void){
    XR_RECOMP_CONTEXT();
    esp-=16;PUSH32(esp,ebx);PUSH32(esp,g_seh_ebp);
    uint32_t world=MEM_READ32(esp+28);
    PUSH32(esp,esi);PUSH32(esp,edi);
    if(td_world_held(_xr_cpu,world)){
        for(unsigned group=0;group<2;group++){
            SET_LO8(eax,group);edi=esp+16;edx=0x4ae20c;
            TD_WORLD(00017BB0,group?0x1aa782:0x1aa74f);
            eax=edi;edx=4;
            do{
                ecx=MEM_READ32(eax);
                if(ecx){
                    xmm0=XMM_SCALAR(MEM_READF(0x4ae200));
                    MEM_WRITEF(ecx+0x184,xmm0.f[0]);
                }
                eax+=4;
            }while(--edx);
        }
    }else{
        eax=MEM_READ32(world+28);PUSH32(esp,eax);ebx=0x60e040;
        TD_WORLD(00188D70,0x1aa7bc);
        ecx=world+0x12adb0;PUSH32(esp,ecx);
        TD_WORLD(0019B1E0,0x1aa7c8);
    }
    edx=MEM_READ32(world+0x12b790);
    edx|=MEM_READ32(world+0x12b794);
    if(edx){
        if(MEM_READ32(0x4d537c)==~0u){
            esi=world;TD_WORLD(001AA920,0x1aa7ea);
        }
        if(!td_world_held(_xr_cpu,world)){
            eax=MEM_READ32(world+0x12b79c);esi=0;
            if((int32_t)eax>0){
                edi=world+0x12b7a8;
                do{
                    ecx=MEM_READ32(edi);
                    eax=MEM_READ32(ecx);
                    uint32_t saved=esp,target=MEM_READ32(eax+4);
                    PUSH32(esp,0x1aa81f);
                    RECOMP_ICALL_SAFE_AT(target,saved,0x1aa81c);
                    eax=MEM_READ32(world+0x12b79c);
                    esi++;edi+=4;
                }while((int32_t)esi<(int32_t)eax);
            }
            ecx=world+0x126b50;PUSH32(esp,ecx);
            TD_WORLD(0018E890,0x1aa839);
            ebx=world+0x4de0;PUSH32(esp,0x1aa844);TD_TIMED(2,TD_NATIVE_CALL(001A20F0));
            esi=world+0x1265c0;TD_WORLD(0018BC90,0x1aa84f);
            edx=MEM_READ32(world+28);eax=world+0x3c910;
            PUSH32(esp,edx);PUSH32(esp,eax);PUSH32(esp,0x1aa85f);
            TD_TIMED(0,TD_NATIVE_CALL(00110AF0));
            td_world_emitters(_xr_cpu,world);
            esi=world+0x3c910;TD_WORLD(00111850,0x1aa90c);
            edi=world;TD_WORLD(001AB560,0x1aa913);
        }
    }
    POP32(esp,edi);POP32(esp,esi);POP32(esp,world);POP32(esp,ebx);
    esp+=24;
}
#undef TD_WORLD
