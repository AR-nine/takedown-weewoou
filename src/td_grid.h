/* Collision mesh traversal. Each entry has three point indices and
 * optionally a fourth. The second triangle reuses two expanded points.
 * Keep callback-visible scratch and the guest return addresses intact. */
#ifdef TD_GRID_RECORD
#define TD_GRID_EDGE(target,op) TD_EDGE(target,op)
static void record_001B2940(TdTape *tape){
#else
#define TD_GRID_EDGE(target,op) op
static void fast_001B2940(void){
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-212;
    PUSH32(g_esp,g_ebx);
    g_ebx=MEM_READ32(frame+8);
    unsigned stride=MEM_READ8(g_ebx+13);
    g_ecx=stride;
    PUSH32(g_esp,g_esi);
    g_esi=MEM_READ32(g_ebx);
    PUSH32(g_esp,g_edi);
    g_edi=g_eax;
    TdPage span_t_esp={0};
#define GRID_RD(off) TD_STREAM_READ32(span_t_esp,g_esp+(off))
#define GRID_WR(off,val) TD_STREAM_WRITE32(span_t_esp,g_esp+(off),val)
    GRID_WR(20,MEM_READ32(g_ebx+4));
    uint32_t end=g_esi+stride*MEM_READ8(g_ebx+14);
    g_edx=0;
    GRID_WR(16,0);
    GRID_WR(24,stride);
    GRID_WR(28,end);
    GRID_WR(12,0);
    while(g_esi<end){
        bool second=GRID_RD(12)!=0;
        PUSH32(g_esp,g_ebx);
        if(!second){
            /* Expand the two shared corners once per face. */
#pragma GCC unroll 2
            for(unsigned i=0;i<2;i++){
                g_edx=MEM_READ8(g_esi+i);
                if(i)PUSH32(g_esp,g_ebx);
                g_eax=g_esp+196+16*i;
                g_ebp=g_seh_ebp=frame;
                PUSH32(g_esp,i?0x001B29B5u:0x001B299Cu);
                TD_GRID_EDGE(0,RECOMP_ABI_CALL(0x001B0F00u,sub_001B0F00));
                g_xmm0=TD_STACK_LOAD(g_eax);
                TD_STACK_STORE(g_esp+80+16*i,g_xmm0);
            }
            g_edx=MEM_READ8(g_esi+2);
            PUSH32(g_esp,g_ebx);
            g_eax=g_esp+164;
        }else{
            g_xmm0=TD_STACK_LOAD(g_esp+116);
            TD_STACK_STORE(g_esp+84,g_xmm0);
            g_edx=MEM_READ8(g_esi+3);
            g_eax=g_esp+180;
        }
        g_ebp=g_seh_ebp=frame;
        PUSH32(g_esp,0x001B29E5u);
        TD_GRID_EDGE(0,RECOMP_ABI_CALL(0x001B0F00u,sub_001B0F00));
        g_xmm0=TD_STACK_LOAD(g_eax);
        g_ecx=g_esp+32;
        PUSH32(g_esp,g_ecx);
        g_edx=g_esp+84;
        PUSH32(g_esp,g_edx);
        g_edx=g_esp+120;
        g_ecx=g_esp+104;
        TD_STACK_STORE(g_edx,g_xmm0);
        g_ebp=g_seh_ebp=frame;
        PUSH32(g_esp,0x001B2A04u);
        TD_GRID_EDGE(0,RECOMP_ABI_CALL(0x001B1050u,sub_001B1050));
        g_esp+=8;
        span_t_esp=(TdPage){0};
        if(g_eax&255){
            /* The hit callback can terminate the traversal or modify
             * the face list. Reload the stride and end from guest RAM. */
            g_ecx=MEM_READ32(frame+16);
            g_eax=GRID_RD(20);
            g_xmm0=TD_STACK_LOAD(g_esp+32);
            uint32_t saved=g_esp;
            PUSH32(g_esp,g_ecx);
            g_edx=g_esp+52;
            PUSH32(g_esp,g_edx);
            GRID_WR(152,g_esi);
            GRID_WR(160,g_eax);
            GRID_WR(156,0);
            TD_STACK_STORE(g_esp+72,g_xmm0);
            uint32_t target=MEM_READ32(frame+12);
            PUSH32(g_esp,0x001B2A3Eu);
            TD_GRID_EDGE(target,RECOMP_ICALL_SAFE_AT(target,saved,0x001B2A3Bu));
            g_esp+=8;
            span_t_esp=(TdPage){0};
            if(!(g_eax&255)){g_eax=0;goto finish;}
            GRID_WR(16,1);
        }
        if(MEM_READ8(g_esi+3)!=255&&!GRID_RD(12)){
            GRID_WR(12,1);
        }else{
            g_esi+=GRID_RD(24);
            GRID_WR(12,0);
        }
        end=GRID_RD(28);
    }
    g_eax=GRID_RD(16);
finish:
    POP32(g_esp,g_edi);
    POP32(g_esp,g_esi);
    POP32(g_esp,g_ebx);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
#undef GRID_RD
#undef GRID_WR
#undef TD_GRID_EDGE
}
