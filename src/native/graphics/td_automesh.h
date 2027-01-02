/* Rigid atomic pass. The caller can replace the list in a callback.
 * Reload the base, count and material flags before using another record. */
#ifdef TD_AUTOMESH_RECORD
#define TD_AUTO_CALL(va,fn) TD_EDGE(0,RECOMP_ABI_CALL(va,fn))
#define TD_AUTO_STRIP() TD_AUTO_CALL(0x00031AB0u,sub_00031AB0)
static void record_00031E10(TdTape *tape) {
#else
#define TD_AUTO_CALL(va,fn) RECOMP_ABI_CALL(va,fn)
#define TD_AUTO_STRIP() TD_MATH_CHILD(00031AB0)
static void fast_00031E10(void) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t frame=g_ebp;
    PUSH32(g_esp,frame);
    const uint32_t mask=MEM_READ32(g_esp+20);
    PUSH32(g_esp,g_edi);
    PUSH32(g_esp,0x31e1b);
    TD_AUTO_CALL(0x00031920u,sub_00031920);
    g_eax=MEM_READ32(0x4d6540);
    PUSH32(g_esp,g_eax);
    PUSH32(g_esp,0x31e26);
    TD_AUTO_CALL(0x001DABA0u,sub_001DABA0);
    SET_LO8(g_eax,MEM_READ8(g_esi));
    g_esp+=4;
    g_edi=0;
    if((int8_t)LO8(g_eax)>0) {
        PUSH32(g_esp,g_ebx);
        g_ebx=0;
        /* A rejected material cannot run a callback. Keep the mesh
         * table live until a submitted strip may replace it. */
        unsigned table=MEM_READ32(g_esi+4);
        int length=(int8_t)LO8(g_eax);
        do {
            g_ecx=table;
            g_edx=MEM_READ16(g_ecx+g_ebx+24)&mask;
            g_eax=g_ecx+g_ebx;
            if(g_edx) {
                g_ecx=MEM_READ32(g_esp+32);
                g_edx=MEM_READ32(g_esp+16);
                PUSH32(g_esp,g_ecx);
                PUSH32(g_esp,g_eax);
                PUSH32(g_esp,g_edx);
                PUSH32(g_esp,0x31e58);
                TD_AUTO_STRIP();
                length=MEM_READS8(g_esi);
                if((int32_t)(g_edi+1)<length)table=MEM_READ32(g_esi+4);
            }
            g_eax=(uint32_t)length;
            g_edi++;
            g_ebx+=28;
        } while((int32_t)g_edi<(int32_t)g_eax);
        POP32(g_esp,g_ebx);
    }
    POP32(g_esp,g_edi);
    POP32(g_esp,frame);
    g_esp+=24;
}
#undef TD_AUTO_STRIP
#undef TD_AUTO_CALL
