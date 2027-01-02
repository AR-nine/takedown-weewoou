/* Direction-specific eligibility map: four route entries per byte. */
static inline void td_rival_eligibility(CPUContext *_xr_cpu,bool forwarded,
                                       unsigned route,unsigned direction){
    SET_LO8(ecx,MEM_READ8(eax+0x363b9));
    if(!LO8(ecx))SET_LO8(eax,0);
    else{
        if(!forwarded)route=MEM_READ16(esp+8);
        edx=forwarded?direction:MEM_READ32(esp+4);
        ecx=2*(route&3)+(edx==0);
        SET_LO8(edx,1u<<ecx);
        SET_LO8(eax,(MEM_READ8(0x498d80+(route>>2))&LO8(edx))!=0);
    }
    esp+=12;
}

TD_NATIVE_ENTRY(001A4150){
    td_rival_eligibility(_xr_cpu,false,0,0);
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
        unsigned direction=eax;
        uint8_t *call=esp>=4108?xr_vector_span(_xr_cpu,esp-12,12,XR_ACCESS_WRITE):NULL;
        if(call){
            xr_ram_scalar_write(call+8,4,edx);
            xr_ram_scalar_write(call+4,4,direction);
            xr_ram_scalar_write(call,4,0x1a666b);
            esp-=12;
            eax=0x6137e0;
        }else{
            PUSH32(esp,edx);PUSH32(esp,eax);
            eax=0x6137e0;PUSH32(esp,0x1a666b);
        }
#if XR_PROFILE_TOP10
        TD_NATIVE_CALL(001A4150);
#else
        /* Keep the guest stack image but forward the already narrowed
         * route and direction across this native call boundary. */
        td_rival_eligibility(_xr_cpu,true,edx,direction);
#endif
        SET_LO8(eax,!LO8(eax));
    }
    esp+=12;
}
