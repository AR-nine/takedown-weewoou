/* Nearest segment contact in a packed collision cell. A record holds
 * either a triangle or a split quad. Keep the actual winning record
 * and triangle half, not just the contact point. */
#ifdef TD_NEAREST_RECORD
#define TD_CELL_CALL(id) TD_EDGE(0,RECOMP_ABI_CALL(0x##id##u,sub_##id))
static void record_001B24A0(TdTape *tape) {
#else
#define TD_CELL_CALL(id) RECOMP_ABI_CALL(0x##id##u,sub_##id)
static void fast_001B24A0(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-0xd4;
    PUSH32(g_esp,g_ebx);
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);
    const uint32_t base=g_esp;
    TdPage span_t_esp={0};
#define TD_CELL_GET(n) TD_STREAM_READ32(span_t_esp,base+(n))
#define TD_CELL_PUT(n,val) TD_STREAM_WRITE32(span_t_esp,base+(n),val)
#define TD_CELL_FLOAT(n) TD_STREAM_READF(span_t_esp,base+(n))
#define TD_CELL_SAVE(n,val) TD_STREAM_WRITEF(span_t_esp,base+(n),val)
#define TD_CELL_EDGE(id,ret) do { \
        g_ebp=g_seh_ebp=frame; \
        PUSH32(g_esp,ret); \
        TD_CELL_CALL(id); \
        span_t_esp=(TdPage){0}; \
    } while(0)
    g_edi=g_eax;
    g_eax=MEM_READ32(g_edi+4);
    g_ebx=MEM_READ8(g_edi+14);
    g_esi=MEM_READ32(g_edi);
    TD_CELL_PUT(0x30,g_eax);
    g_eax=MEM_READ8(g_edi+13);
    g_ebx=g_esi+g_ebx*g_eax;
    TD_CELL_PUT(0x28,0);
    TD_CELL_PUT(0x2c,0);
    TD_CELL_PUT(0x18,0);
    g_ecx=MEM_READ32(frame+12);
    g_xmm0=XMM_SCALAR(MEM_READF(g_ecx+0x50));
    TD_CELL_SAVE(0x1c,g_xmm0.f[0]);
    if(g_esi>=g_ebx)goto none;

    do {
        g_eax=TD_CELL_GET(0x18);
        PUSH32(g_esp,g_edi);
        if(!g_eax){
            g_edx=MEM_READ8(g_esi);
            g_eax=base+0x40;
            TD_CELL_EDGE(001B0F00,0x001b2505u);
            g_xmm0=XMM_MEM(g_eax);
            g_edx=MEM_READ8(g_esi+1);
            PUSH32(g_esp,g_edi);
            g_eax=base+0xc0;
            TD_STACK_STORE(base+0x50,g_xmm0);
            TD_CELL_EDGE(001B0F00,0x001b251eu);
            g_xmm0=XMM_MEM(g_eax);
            g_edx=MEM_READ8(g_esi+2);
            TD_STACK_STORE(base+0x60,g_xmm0);
            PUSH32(g_esp,g_edi);
            g_eax=base+0xd0;
        }else{
            /* The second half shares two of the three unpacked points. */
            g_xmm0=TD_STACK_LOAD(base+0x70);
            g_edx=MEM_READ8(g_esi+3);
            TD_STACK_STORE(base+0x50,g_xmm0);
            g_eax=base+0x80;
        }
        TD_CELL_EDGE(001B0F00,0x001b254eu);
        g_xmm0=XMM_MEM(g_eax);
        g_edx=base+0x20;
        PUSH32(g_esp,g_edx);
        PUSH32(g_esp,base+0x24);
        PUSH32(g_esp,base+0x38);
        g_edx=base+0x70;
        PUSH32(g_esp,g_edx);
        PUSH32(g_esp,base+0x60);
        g_eax=MEM_READ32(frame+8);
        g_ecx=base+0x50;
        TD_STACK_STORE(base+0x70,g_xmm0);
        TD_CELL_EDGE(001B2230,0x001b257eu);
        g_esp+=20;

        if(g_eax&255){
            g_xmm0=XMM_SCALAR(TD_CELL_FLOAT(0x38));
            g_xmm1=XMM_SCALAR(TD_CELL_FLOAT(0x1c));
            /* Equal or unordered distances retain the first contact. */
            if(g_xmm1.f[0]>g_xmm0.f[0]){
                g_xmm1=TD_STACK_LOAD(base+0x50);
                g_ecx=TD_CELL_GET(0x18);
                TD_STACK_STORE(base+0x90,g_xmm1);
                g_xmm1=TD_STACK_LOAD(base+0x60);
                TD_CELL_SAVE(0x1c,g_xmm0.f[0]);
                g_xmm0=XMM_SCALAR(TD_CELL_FLOAT(0x24));
                TD_STACK_STORE(base+0xa0,g_xmm1);
                g_xmm1=TD_STACK_LOAD(base+0x70);
                TD_CELL_SAVE(0x34,g_xmm0.f[0]);
                g_xmm0=XMM_SCALAR(TD_CELL_FLOAT(0x20));
                TD_STACK_STORE(base+0xb0,g_xmm1);
                TD_CELL_PUT(0x28,g_esi);
                TD_CELL_PUT(0x2c,g_ecx);
                TD_CELL_SAVE(0x3c,g_xmm0.f[0]);
            }
        }
        if(MEM_READ8(g_esi+3)!=255 && !(g_eax=TD_CELL_GET(0x18))){
            TD_CELL_PUT(0x18,1);
        }else{
            g_eax=MEM_READ8(g_edi+13);
            g_esi+=g_eax;
            TD_CELL_PUT(0x18,0);
        }
    }while(g_esi<g_ebx);

    g_ebx=TD_CELL_GET(0x28);
    if(!g_ebx)goto none;
    g_edx=MEM_READ32(frame+8);
    g_xmm0=XMM_SCALAR(TD_CELL_FLOAT(0x1c));
    g_edx+=16;
    TD_CELL_SAVE(0x20,g_xmm0.f[0]);
    TD_CELL_PUT(0x24,g_edx);
    g_esi=MEM_READ32(frame+8);
    g_edi=TD_CELL_GET(0x24);
    g_xmm0=XMM_MEM(g_edi);
    g_xmm0=td_vec_SUB(g_xmm0,XMM_MEM(g_esi));
    g_xmm1=XMM_SCALAR(TD_CELL_FLOAT(0x20));
    g_xmm1=XMM_SHUFFLE(g_xmm1,g_xmm1,0);
    g_xmm0=td_ps_op(TD_PS_MUL,g_xmm0,g_xmm1);
    g_xmm0=td_vec_ADD(g_xmm0,XMM_MEM(g_esi));
    TD_STACK_STORE(base+0x40,g_xmm0);
    g_edi=MEM_READ32(frame+12);
    g_ecx=TD_CELL_GET(0x40);
    g_edx=TD_CELL_GET(0x44);
    g_eax=g_edi;
    MEM_WRITE32(g_eax,g_ecx);
    g_ecx=TD_CELL_GET(0x48);
    MEM_WRITE32(g_eax+4,g_edx);
    g_edx=TD_CELL_GET(0x4c);
    MEM_WRITE32(g_eax+8,g_ecx);
    MEM_WRITE32(g_eax+12,g_edx);

    g_eax=base+0xb0;
    PUSH32(g_esp,g_eax);
    g_ecx=base+0xa0;
    g_eax=base+0x90;
    g_esi=base+0x80;
    TD_CELL_EDGE(001B0FE0,0x001b26a0u);
    g_xmm0=XMM_MEM(g_eax);
    g_ecx=TD_CELL_GET(0x30);
    g_edx=TD_CELL_GET(0x2c);
    XMM_STORE(g_edi+16,g_xmm0);
    g_xmm0=XMM_SCALAR(TD_CELL_FLOAT(0x1c));
    MEM_WRITEF(g_edi+0x50,g_xmm0.f[0]);
    g_xmm0=XMM_SCALAR(TD_CELL_FLOAT(0x34));
    g_esp+=4;
    MEM_WRITEF(g_edi+0x54,g_xmm0.f[0]);
    g_xmm0=XMM_SCALAR(TD_CELL_FLOAT(0x3c));
    MEM_WRITE32(g_edi+0x60,g_ebx);
    MEM_WRITE32(g_edi+0x68,g_ecx);
    MEM_WRITE32(g_edi+0x64,g_edx);
    MEM_WRITEF(g_edi+0x58,g_xmm0.f[0]);
    g_eax=1;
    goto done;
none:
    g_eax=0;
done:
    POP32(g_esp,g_edi);
    POP32(g_esp,g_esi);
    POP32(g_esp,g_ebx);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
#undef TD_CELL_GET
#undef TD_CELL_PUT
#undef TD_CELL_FLOAT
#undef TD_CELL_SAVE
#undef TD_CELL_EDGE
#undef TD_CELL_CALL
}
