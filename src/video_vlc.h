#pragma once
// Decode one MSB-first symbol. A zero length redirects to a second
// table. Peek over word boundaries without consuming lookahead.
void td_002D087C(CPUContext *_xr_cpu) {
    uint32_t state=g_ecx, table=g_edx;
    PUSH32(g_esp,g_ebx);
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);
    PUSH32(g_esp,state);
    uint32_t next=MEM_READ32(state+8), left=MEM_READ32(state+4);
    uint32_t word=MEM_READ32(state), header=MEM_READ16(table);
    for(;;){
        unsigned width=header&15;
        if((int32_t)left<=0){
            word=MEM_READ32(next);
            next+=4;
            left+=32;
        }
        uint32_t peek=word;
        unsigned shift=left-width;
        if(left<width){
            peek=(word<<16)|MEM_READ16(next+2);
            shift+=16;
        }
        unsigned index=(peek>>(shift&31))&((1u<<width)-1);
        table+=2*(index+1);
        uint32_t entry=MEM_READ16(table);
        if(entry&15){
            left-=entry&15;
            g_eax=entry>>4;
            break;
        }
        table+=2*(entry>>4);
        header=MEM_READ16(table);
        left-=header>>4;
    }
    POP32(g_esp,g_ecx);
    if((int32_t)left<=0){
        word=MEM_READ32(next);
        next+=4;
        left+=32;
    }
    g_edx=word;
    MEM_WRITE32(g_ecx+8,next);
    MEM_WRITE32(g_ecx+4,left);
    MEM_WRITE32(g_ecx,word);
    POP32(g_esp,g_edi);
    POP32(g_esp,g_esi);
    POP32(g_esp,g_ebx);
    g_esp+=4;
}
