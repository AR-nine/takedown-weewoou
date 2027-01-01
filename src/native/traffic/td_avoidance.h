/* Project surrounding vehicles onto the traffic car's heading. Keep
 * the direction-specific reaction callbacks and their cooldowns in
 * guest order, including a second candidate after a successful turn. */
#ifdef TD_AVOIDANCE_RECORD
#define TD_AVOID_CALL(id) TD_EDGE(0,RECOMP_ABI_CALL(0x##id##u,sub_##id))
static void record_001A9170(TdTape *tape) {
#else
#define TD_AVOID_CALL(id) RECOMP_ABI_CALL(0x##id##u,sub_##id)
static void fast_001A9170(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-20;
    g_xmm5=XMM_SCALAR(MEM_READF(0x60EA20));
    PUSH32(g_esp,g_ebx);
    g_ebx=MEM_READ32(frame+12);
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);
    g_esi=g_eax;
    TdPage car={0},nearby={0},span_t_esp={0};
#define TD_AVOID_SAVE(n,val) TD_STREAM_WRITEF(span_t_esp,g_esp+(n),val)
#define TD_AVOID_READ(n) TD_STREAM_READF(span_t_esp,g_esp+(n))
#define TD_AVOID_EDGE(id,ret) do { \
        g_ebp=g_seh_ebp=frame; \
        PUSH32(g_esp,ret); \
        TD_AVOID_CALL(id); \
        car=nearby=span_t_esp=(TdPage){0}; \
    } while(0)
    TD_AVOID_SAVE(20,g_xmm5.f[0]);
    MEM_WRITE8(g_esp+15,0);
    if((int32_t)g_ebx>0){
        g_ecx=MEM_READ32(frame+8)+0x30;
        g_eax=g_esi+0xF0;
        g_edx=g_ebx;
        do{
            RecompXmm origin=TD_VECTOR_LOAD(car,g_esi+0xA0);
            RecompXmm target=TD_VECTOR_LOAD(nearby,g_ecx);
            RecompXmm forward=TD_VECTOR_LOAD(car,g_esi+0x90);
            RecompXmm p=td_dot_product_lanes(td_vec_SUB(target,origin),forward);
            g_xmm1=XMM_SHUFFLE(p,p,0x39);
            g_xmm2=XMM_SHUFFLE(p,p,0x4E);
            g_edi=g_esp+16;
            TD_AVOID_SAVE(16,(p.f[0]+p.f[1])+p.f[2]);
            g_xmm0=XMM_SCALAR(TD_AVOID_READ(16));
            TD_STREAM_WRITEF(car,g_eax,g_xmm0.f[0]);
            g_eax+=4;
            g_ecx+=0x70;
        }while(--g_edx);
    }

    if(!(g_xmm5.f[0]>TD_STREAM_READF(car,g_esi+0x164)))goto done;
    g_eax=TD_STREAM_READ32(car,g_esi+0x114);
    g_xmm3=XMM_ZERO();
    g_xmm0=XMM_SCALAR(MEM_READF(0x3B168C));
    MEM_WRITEF(g_eax+0x28,g_xmm3.f[0]);
    TD_STREAM_WRITEF(car,g_esi+0x124,g_xmm0.f[0]);
    g_xmm0=XMM_SCALAR(TD_STREAM_READF(car,g_esi+0xC4));
    float threshold=MEM_READF(0x3B1688);
    TD_STREAM_WRITEF(car,g_esi+0x164,g_xmm5.f[0]);
    if(!(g_xmm0.f[0]>threshold))goto clear;
    g_edi=0;
    if((int32_t)g_ebx<=0)goto clear;
    g_eax=MEM_READ32(frame+8);
    g_ecx=g_eax+0x40;
    g_ebx=0;
    MEM_WRITE32(g_esp+16,g_ecx);
    for(;;){
        g_edx=MEM_READ8(g_esi+0x177)+g_ebx;
        g_xmm0=XMM_SCALAR(MEM_READF(0x647C34+4*g_edx));
        TD_AVOID_SAVE(28,g_xmm0.f[0]);
        if(g_xmm0.f[0]>=g_xmm3.f[0]){
            g_xmm1=XMM_SCALAR(MEM_READF(0x3B17E8));
            if(g_xmm1.f[0]>g_xmm0.f[0]){
                g_ecx=MEM_READ32(g_esp+16);
                RecompXmm target=TD_VECTOR_LOAD(nearby,g_ecx);
                RecompXmm forward=TD_VECTOR_LOAD(car,g_esi+0x90);
                RecompXmm p=td_dot_product_lanes(forward,target);
                g_xmm2=XMM_SHUFFLE(p,p,0x39);
                g_xmm4=XMM_SHUFFLE(p,p,0x4E);
                g_edx=g_esp+24;
                TD_AVOID_SAVE(24,(p.f[0]+p.f[1])+p.f[2]);
                g_xmm1=XMM_SCALAR(TD_AVOID_READ(24));
                if(g_xmm1.f[0]>g_xmm3.f[0]){
                    g_ecx=MEM_READ32(g_esp+28);
                    PUSH32(g_esp,g_ecx);
                    PUSH32(g_esp,g_edi);
                    PUSH32(g_esp,g_eax);
                    g_ecx=g_esi;
                    TD_AVOID_EDGE(001A9360,0x001A92DAu);
                    if(LO8(g_eax)){
                        g_xmm5.f[0]+=MEM_READF(0x3B16E8);
                        MEM_WRITEF(g_esi+0x164,g_xmm5.f[0]);
                        MEM_WRITE8(g_esp+15,1);
                    }
                }else{
                    PUSH32(g_esp,g_edi);
                    PUSH32(g_esp,g_eax);
                    TD_AVOID_EDGE(001A9600,0x001A92F7u);
                    if(LO8(g_eax)){
                        g_xmm0=XMM_SCALAR(TD_AVOID_READ(20));
                        g_xmm0.f[0]+=MEM_READF(0x3A5600);
                        MEM_WRITEF(g_esi+0x164,g_xmm0.f[0]);
                        MEM_WRITE8(g_esp+15,1);
                    }
                }
            }
        }
        g_ecx=MEM_READ32(g_esp+16);
        g_eax=MEM_READ32(frame+12);
        g_edi++;
        g_ecx+=0x70;
        g_ebx+=0xFE;
        MEM_WRITE32(g_esp+16,g_ecx);
        if((int32_t)g_edi>=(int32_t)g_eax)break;
        g_xmm5=XMM_SCALAR(TD_AVOID_READ(20));
        g_xmm3=XMM_ZERO();
        g_eax=MEM_READ32(frame+8);
    }
    SET_LO8(g_eax,MEM_READ8(g_esp+15));
    if(LO8(g_eax))goto done;
clear:
    if(MEM_READ8(g_esi+0x172)==1){
        MEM_WRITE8(g_esi+0x172,0);
        MEM_WRITE8(g_esi+0x170,0xFF);
    }
done:
    POP32(g_esp,g_edi);
    POP32(g_esp,g_esi);
    POP32(g_esp,g_ebx);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=12;
#undef TD_AVOID_EDGE
#undef TD_AVOID_SAVE
#undef TD_AVOID_READ
#undef TD_AVOID_CALL
}
