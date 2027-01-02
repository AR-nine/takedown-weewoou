/* Direction-specific eligibility map: four route entries per byte. */
TD_NATIVE_ENTRY(001A4150){
    SET_LO8(ecx,MEM_READ8(eax+0x363b9));
    if(!LO8(ecx))SET_LO8(eax,0);
    else{
        unsigned route=MEM_READ16(esp+8);
        edx=MEM_READ32(esp+4);
        ecx=2*(route&3)+(edx==0);
        SET_LO8(edx,1u<<ecx);
        SET_LO8(eax,(MEM_READ8(0x498d80+(route>>2))&LO8(edx))!=0);
    }
    esp+=12;
}

void sub_001A6610(void){
    XR_RECOMP_CONTEXT();
    unsigned table=MEM_READ32(MEM_READ32(edx+64));
    PUSH32(esp,esi);
    unsigned id=MEM_READ32(table+4*MEM_READ32(esp+8));
    eax=id==255?0:0x60ec2c+76*id;
    unsigned path=MEM_READ32(eax);
    POP32(esp,esi);
    if((int32_t)ecx>=(int32_t)MEM_READ32(path+16)){
        SET_LO8(eax,0);
    }else{
        if(!ecx){
            PUSH32(esp,ebx);
            bool first=MEM_READ8(edx+0x114)!=0;
            POP32(esp,ebx);
            if(first){ SET_LO8(eax,1);esp+=12;return; }
        }
        edx=(MEM_READ16(eax+4)+ecx)&65535;
        eax=MEM_READ32(esp+8);
        PUSH32(esp,edx);PUSH32(esp,eax);
        eax=0x6137e0;
        PUSH32(esp,0x1a666b);
        TD_NATIVE_CALL(001A4150);
        SET_LO8(eax,!LO8(eax));
    }
    esp+=12;
}
