#pragma once
/* Normalize XYZ and apply the same scale to the auxiliary lane. */
void sub_000FF030(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,32);
    xmm1=XMM_MEM(eax);
    RecompXmm p=td_dot_product_lanes(xmm1,xmm1);
    xmm2=XMM_SHUFFLE(p,p,0x39);
    xmm3=XMM_SHUFFLE(p,p,0x4e);
    p.f[0]=1.f/sqrtf((p.f[0]+p.f[1])+p.f[2]);
    XMM_STORE(esp+16,p);
    xmm1=td_dot_product_lanes(xmm1,XMM_SHUFFLE(p,p,0));
    XMM_STORE(eax,xmm1);
    eax=esp+12;
    MEM_WRITEF(eax,p.f[0]);
    xmm0=XMM_SCALAR(p.f[0]);
    esp=frame+8;
}

/* Clear sign bits without converting NaN payloads or signed zero. */
void sub_000FF090(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,28);
    PUSH32(esp,esi);
    MEM_WRITE32(esp+12,0x7fffffffu);
    RecompXmm mask=XMM_SCALAR(MEM_READF(esp+12));
    xmm0=XMM_AND(XMM_SHUFFLE(mask,mask,0),XMM_MEM(MEM_READ32(frame+8)));
    XMM_STORE(esp+16,xmm0);
    ecx=eax;
    for(unsigned j=0;j<16;j+=4){
        edx=MEM_READ32(esp+16+j);
        MEM_WRITE32(ecx+j,edx);
    }
    POP32(esp,esi);
    esp=frame+8;
}

/* Remove the normal component, leaving the tangent velocity. */
void sub_00106630(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,16);
    RecompXmm normal=XMM_MEM(MEM_READ32(eax+0x204)+32);
    RecompXmm velocity=XMM_MEM(eax+224);
    RecompXmm p=td_dot_product_lanes(normal,velocity);
    xmm1=XMM_SHUFFLE(p,p,0x39);
    xmm3=XMM_SHUFFLE(p,p,0x4e);
    ecx=edx=esp+12;
    p.f[0]=(p.f[0]+p.f[1])+p.f[2];
    MEM_WRITEF(ecx,p.f[0]);
    xmm2=td_dot_product_lanes(normal,XMM_SHUFFLE(p,p,0));
    xmm0=td_vec_SUB(velocity,xmm2);
    XMM_STORE(eax+224,xmm0);
    esp=frame+8;
}

void sub_00106600(void){
    XR_RECOMP_CONTEXT();
    unsigned p=MEM_READ32(ecx+0x204)+48;
    PUSH32(esp,esi);
    ecx=eax;
    for(unsigned j=0;j<16;j+=4){
        edx=MEM_READ32(p+j);
        MEM_WRITE32(ecx+j,edx);
    }
    POP32(esp,esi);
    esp+=4;
}

/* Shared 96-byte state clear. The explicit zeroes after REP matter
 * when the guest direction flag is set. */
static inline void td_clear_contact(CPUContext *_xr_cpu,bool full){
    if(full){
        xmm1=XMM_ZERO();edx=ecx;PUSH32(esp,ebx);
    }
    PUSH32(esp,esi);PUSH32(esp,edi);
    if(full){
        MEM_WRITE8(edx+0x210,0);MEM_WRITE8(edx+0x20e,0);
        MEM_WRITE8(edx+0x218,255);
    }else{
        MEM_WRITE8(edx+0x1353,MEM_READ8(edx+0x1353)|4);
        MEM_WRITE8(edx+0x212,0);
    }
    eax=0;ecx=24;edi=esi=edx+0x160;
    xr_recomp_rep_store(4);
    xmm0=XMM_ZERO();
    if(_xr_cpu->df){
        XMM_STORE(edx+0x160,xmm0);XMM_STORE(edx+0x170,xmm0);
        MEM_WRITE16(edx+0x190,0);MEM_WRITE32(edx+0x194,0);MEM_WRITE32(edx+0x198,0);
    }
    POP32(esp,edi);POP32(esp,esi);
    if(full){XMM_STORE(edx+0x150,xmm0);POP32(esp,ebx);}
    esp+=4;
}
void sub_00104840(void){XR_RECOMP_CONTEXT();td_clear_contact(_xr_cpu,false);}
void sub_00109E40(void){XR_RECOMP_CONTEXT();td_clear_contact(_xr_cpu,true);}

/* Emit minimum and maximum sweep endpoints on three axes. Each endpoint
 * has an untouched byte at +7. Publish the count after all six stores. */
void sub_00111AC0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,esi);
    unsigned bounds=eax+128+48*ecx;
    unsigned count=MEM_READ32(eax+0x1cb74);
    unsigned first=eax+0xe5f0+8*count;
    for(unsigned axis=0;axis<3;axis++){
        xmm0=XMM_SCALAR(MEM_READF(bounds+4*axis));
        xmm1=XMM_SCALAR(MEM_READF(bounds+16+4*axis));
        unsigned pair=first+axis*0x4c80;
        MEM_WRITE16(pair+4,ecx);MEM_WRITEF(pair,xmm0.f[0]);MEM_WRITE8(pair+6,1);
        edx=pair+8;
        MEM_WRITE16(edx+4,ecx);MEM_WRITEF(edx,xmm1.f[0]);MEM_WRITE8(edx+6,0);
    }
    MEM_WRITE32(eax+0x1cb74,count+2);
    POP32(esp,esi);
    esp+=4;
}

/* Select the first ratio below the threshold, or keep the last one. */
void sub_00121B50(void){
    XR_RECOMP_CONTEXT();
    edx=MEM_READ32(ecx+132);
    xmm1=XMM_SCALAR(MEM_READF(ecx+40)*MEM_READF(0x3b17b8));
    xmm2.f[0]/=MEM_READF(esp+4);
    eax=1;
    PUSH32(esp,esi);
    if((int32_t)edx<=1)xmm0=XMM_SCALAR(MEM_READF(esp+8));
    else{
        unsigned limit=edx;
        float factor=MEM_READF(ecx+32);
        edx=ecx+8;
        do{
            xmm0=XMM_SCALAR((MEM_READF(edx)*factor)*xmm2.f[0]);
            if(!(xmm0.f[0]>xmm1.f[0]))break;
            ++eax;edx+=4;
        }while(eax<limit);
    }
    MEM_WRITEF(ecx+84,xmm0.f[0]);
    POP32(esp,esi);
    esp+=8;
}

void sub_0010E610(void){
    XR_RECOMP_CONTEXT();
    eax=MEM_READ32(edx+0xcc4);
    PUSH32(esp,ebx);PUSH32(esp,esi);
    unsigned dst=eax+0x1000;
    for(unsigned i=0;i<12;i+=4)MEM_WRITE32(dst+i,MEM_READ32(ecx+i));
    unsigned flags=MEM_READ8(dst+21)|24;
    xmm0=XMM_SCALAR(MEM_READF(0x60ea20));
    MEM_WRITE8(dst+21,flags);MEM_WRITEF(dst+12,xmm0.f[0]);
    ecx=MEM_READ32(edx+0xcc4);
    MEM_WRITE8(ecx+0x1016,MEM_READ8(ecx+0x1016)|240);
    SET_LO8(ecx,flags&0xf9);
    SET_LO8(edx,2);
    POP32(esp,esi);POP32(esp,ebx);
    if(MEM_READ8(dst+20)!=2){
        SET_LO8(ecx,LO8(ecx)|1);
        MEM_WRITE8(dst+20,2);
    }
    MEM_WRITE8(dst+21,LO8(ecx));
    esp+=4;
}

/* Compact a state record without touching reserved holes. */
void sub_00102B80(void){
    XR_RECOMP_CONTEXT();
    static const unsigned char src[]={8,12,60,104,136,132,140,144};
    static const unsigned char dst[]={4,8,12,16,28,24,32,36};
    MEM_WRITE8(eax,1);
    for(unsigned j=0;j<3;j++)MEM_WRITE8(eax+1+j,MEM_READ8(ecx+160+j));
#pragma GCC unroll 8
    for(unsigned j=0;j<8;j++){
        edx=MEM_READ32(ecx+src[j]);
        MEM_WRITE32(eax+dst[j],edx);
    }
    MEM_WRITE8(eax+40,MEM_READ8(ecx+148));
    SET_LO8(edx,MEM_READ8(ecx+149));
    MEM_WRITE8(eax+41,LO8(edx));
    ecx=MEM_READ32(ecx+152);
    MEM_WRITE32(eax+44,ecx);
    esp+=4;
}
