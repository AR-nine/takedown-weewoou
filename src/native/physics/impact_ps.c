/* Gather the two impact transforms and auxiliary frames in guest
 * order. Row copies are bit-preserving even for non-finite padding. */
void sub_0010A9D0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-12;
    eax=MEM_READ32(frame+8);
    MEM_WRITE32(eax+0x1e4,0);
    PUSH32(esp,esi);
    MEM_WRITE32(eax+0x1e0,MEM_READ8(frame+12));
    for(unsigned k=0;k<2;k++){
        unsigned dst=eax+k*0xf0,body=k?ecx:edx;
        MEM_WRITE32(dst,MEM_READ32(body+0x208));
        unsigned basis=MEM_READ32(body+0x204);
        if(k)edx=basis;else esi=basis;
        for(unsigned j=0;j<8;j++){
            unsigned pos=j<4?basis+j*16:body+0x30+j*16;
            xmm0=XMM_MEM(pos);
            XMM_STORE(dst+0x30+j*16,xmm0);
        }
    }
    PUSH32(esp,0x10aac7);
    TD_NATIVE_CALL(0010ABC0);
    POP32(esp,esi);
    esp=frame+8;
}
