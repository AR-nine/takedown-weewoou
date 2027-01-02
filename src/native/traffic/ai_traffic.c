/* Follow the linked traffic group, then retire in reverse order.
 * Use the existing guest frames as the work stack, including return PCs. */
void sub_001A75A0(void){
    XR_RECOMP_CONTEXT();
    unsigned root=esp;
    for(;;){
        PUSH32(esp,esi);PUSH32(esp,edi);
        esi=edi=ecx;
        SET_LO8(ecx,MEM_READ8(edi+0x17a)|1u);
        MEM_WRITE8(edi+0x17a,LO8(ecx));
        PUSH32(esp,0x1a75ba);
        RECOMP_ABI_CALL(0x001A8C30u,sub_001A8C30);
        SET_LO8(eax,MEM_READ8(0x649b97));
        ecx=MEM_READ32(edi+0x110);
        if(!ecx||(!LO8(eax)&&(MEM_READ8(edi+0x174)&2)))break;
        PUSH32(esp,0x1a75e1);
    }
    for(;;){
        PUSH32(esp,1);eax=edi;esi=0x6137e0;
        PUSH32(esp,0x1a75ef);
        RECOMP_ABI_CALL(0x001A3970u,sub_001A3970);
        MEM_WRITE8(edi+0x174,0);
        POP32(esp,edi);POP32(esp,esi);
        esp+=4;
        if(esp==root+4)return;
    }
}
