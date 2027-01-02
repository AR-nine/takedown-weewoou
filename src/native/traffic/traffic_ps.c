/* Directional traffic entry selection. Preserve the byte cursor wrap
 * before reduction and avoid the recompiler's 64-bit signed division. */
void sub_001A6860(void){
    XR_RECOMP_CONTEXT();
    unsigned offset=LO8(ecx);
    ecx=MEM_READ8(esp+4)?eax-offset:eax+offset;
    unsigned slot=esi+32+ecx*4, pos=esi+0x10c+ecx;
    edx=MEM_READ32(slot);
    if((int32_t)MEM_READ32(edx+16)<=0){
        MEM_WRITE8(edi,255);eax=0;
    }else{
        /* A store of the cursor to the same byte is idempotent.
         * Retain the second load on MMIO or non-canonical mappings. */
        unsigned old=MEM_READ8(pos);
        MEM_WRITE8(edi,old);
        unsigned next=((pos>=4096 && pos<XR_KERNEL_DATA_BASE &&
                        edi>=4096 && edi<XR_KERNEL_DATA_BASE ? old:MEM_READ8(pos))+1)&255;
        MEM_WRITE8(pos,next);
        PUSH32(esp,ebx);
        unsigned count=MEM_READ32(MEM_READ32(slot)+16);
        /* The common rollover equals the limit exactly. */
        edx=next<count?next:next==count?0:count?next%count:0;
        POP32(esp,ebx);
        MEM_WRITE8(pos,edx);
        if(!MEM_READ32(slot))MEM_WRITE8(edi,255);
        eax=MEM_READ32(slot);
    }
    esp+=8;
}
