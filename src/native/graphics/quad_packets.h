#pragma once
/* Build the three rectangle variants with a shared anchor transform.
 * Keep the two products rounded before subtraction, including the
 * observable SIMD spill slots. The handler is part of the guest packet. */
static inline void td_quad_origin(CPUContext *_xr_cpu,unsigned anchor,unsigned point,
                                  unsigned tmp,float width,float height){
    MEM_WRITEF(tmp+8,MEM_READF(anchor)*width);
    MEM_WRITEF(tmp+12,MEM_READF(anchor+4)*height);
    float x=MEM_READF(point)-MEM_READF(tmp+8);
    float y=MEM_READF(point+4)-MEM_READF(tmp+12);
    MEM_WRITEF(tmp,x);MEM_WRITEF(tmp+4,y);
    MEM_WRITEF(eax,x);MEM_WRITEF(eax+4,y);
}

static inline void td_quad_packet(CPUContext *_xr_cpu,bool adjust){
    unsigned frame=td_simd_frame(_xr_cpu,28);
    PUSH32(esp,edi);
    eax=MEM_READ32(frame+8);
    float unit=MEM_READF(0x3b168c);
    xmm1=XMM_SCALAR(unit/MEM_READF(ecx));
    MEM_WRITEF(eax+32,xmm1.f[0]);
    MEM_WRITEF(eax+36,unit/MEM_READF(ecx+4));
    MEM_WRITE32(eax+40,MEM_READ32(frame+12));
    if(adjust){
        xmm1=XMM_SCALAR(MEM_READF(frame+16)+unit);
        MEM_WRITEF(eax+44,xmm1.f[0]);
    }else MEM_WRITE32(eax+44,MEM_READ32(frame+16));
    td_quad_origin(_xr_cpu,edx,esi,esp+16,MEM_READF(ecx),MEM_READF(ecx+4));
    edx=MEM_READ32(ecx);MEM_WRITE32(eax+8,edx);
    ecx=MEM_READ32(ecx+4);MEM_WRITE32(eax+12,ecx);
    xmm0=XMM_MEM(0x557990);
    XMM_STORE(eax+16,xmm0);
    MEM_WRITE32(eax+60,adjust?0xf9ce0:0xfae00);
    esp=frame+20;
}
void sub_000FAD30(void){XR_RECOMP_CONTEXT();td_quad_packet(_xr_cpu,false);}
void sub_000F9C00(void){XR_RECOMP_CONTEXT();td_quad_packet(_xr_cpu,true);}

void sub_000FB810(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,28);
    PUSH32(esp,esi);
    eax=MEM_READ32(frame+8);
    xmm2=XMM_SCALAR(MEM_READF(0x409884));
    float unit=MEM_READF(0x3b168c),width=xmm1.f[0],height=xmm2.f[0];
    xmm3=XMM_SCALAR(unit/width);
    MEM_WRITE32(eax+40,MEM_READ32(frame+12));
    MEM_WRITE32(eax+44,MEM_READ32(frame+16));
    MEM_WRITEF(eax+32,xmm3.f[0]);MEM_WRITEF(eax+36,unit/height);
    td_quad_origin(_xr_cpu,ecx,edx,esp+8,width,height);
    MEM_WRITEF(esp+24,width);MEM_WRITEF(esp+28,height);
    MEM_WRITEF(eax+8,width);MEM_WRITEF(eax+12,height);
    edx=MEM_READ32(frame+20);ecx=MEM_READ32(esp+28);
    xmm0=XMM_MEM(edx);
    XMM_STORE(eax+16,xmm0);
    MEM_WRITE32(eax+60,0xfb900);
    esp=frame+24;
}

/* The link starts at +8. Re-read after the first store for circular lists. */
void sub_001E0950(void){
    XR_RECOMP_CONTEXT();
    eax=MEM_READ32(esp+4);
    ecx=MEM_READ32(eax+4);
    if(ecx){
        ecx=MEM_READ32(eax+12);edx=MEM_READ32(eax+8);
        MEM_WRITE32(ecx,edx);
        ecx=MEM_READ32(eax+8);edx=MEM_READ32(eax+12);
        MEM_WRITE32(ecx+4,edx);
    }
    esp+=4;
}
