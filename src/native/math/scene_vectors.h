#pragma once
/* Preserve the translated stack layout for callers inspecting spill slots. */
static inline unsigned td_simd_frame(CPUContext *_xr_cpu,unsigned reserve){
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-reserve;
    return frame;
}

/* All three length operations expose the two cyclic rotations to callers. */
static inline void td_norm3(CPUContext *_xr_cpu,unsigned kind){
    unsigned frame=td_simd_frame(_xr_cpu,kind==0?32:16);
    RecompXmm v=XMM_MEM(eax);
    RecompXmm p=td_dot_product_lanes(v,v);
    xmm1=XMM_SHUFFLE(p,p,0x39);
    xmm2=XMM_SHUFFLE(p,p,0x4e);
    float len=(p.f[0]+p.f[1])+p.f[2];
    if(!kind){
        len=sqrtf(len);
        p.f[0]=len;
        XMM_STORE(esp+16,p);
    }
    ecx=esp+12;
    MEM_WRITEF(ecx,len);
    if(kind==2){
        xmm0=XMM_SCALAR(MEM_READF(0x3b191c));
        SET_LO8(eax,xmm0.f[0]>len);
    }else xmm0=XMM_SCALAR(len);
    esp=frame+8;
}
void sub_00013C10(void){XR_RECOMP_CONTEXT();td_norm3(_xr_cpu,0);}
void sub_00038BC0(void){XR_RECOMP_CONTEXT();td_norm3(_xr_cpu,1);}
void sub_0003B060(void){XR_RECOMP_CONTEXT();td_norm3(_xr_cpu,2);}

static inline void td_update_vec(CPUContext *_xr_cpu,bool mul){
    unsigned frame=td_simd_frame(_xr_cpu,12);
    xmm1=XMM_MEM(ecx);
    xmm0=XMM_MEM(MEM_READ32(frame+8));
    PUSH32(esp,esi);
    xmm1=mul?td_dot_product_lanes(xmm1,xmm0):td_vec_ADD(xmm1,xmm0);
    XMM_STORE(ecx,xmm1);
    edx=eax;
    /* The output can overlap the updated operand by a single word. */
    if(eax==ecx && ecx>=4096 && ecx<=XR_KERNEL_DATA_BASE-16){
        ecx=xmm1.u[3];
    }else if(eax-ecx>=16u && ecx-eax>=16u &&
             eax>=4096 && eax<=XR_KERNEL_DATA_BASE-16 &&
             ecx>=4096 && ecx<=XR_KERNEL_DATA_BASE-16){
        XMM_STORE(eax,xmm1);
        ecx=xmm1.u[3];
    }else{
        for(unsigned j=0;j<12;j+=4)MEM_WRITE32(eax+j,MEM_READ32(ecx+j));
        ecx=MEM_READ32(ecx+12);
        MEM_WRITE32(eax+12,ecx);
    }
    POP32(esp,esi);
    esp=frame+12;
}
void sub_00013BD0(void){XR_RECOMP_CONTEXT();td_update_vec(_xr_cpu,false);}
void sub_000328B0(void){XR_RECOMP_CONTEXT();td_update_vec(_xr_cpu,true);}

void sub_000328F0(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,0);
    edx=MEM_READ32(frame+8);
    RecompXmm a=XMM_MEM(ecx),b=XMM_MEM(edx);
    xmm1=XMM_SHUFFLE(b,b,0xd2);
    xmm2=XMM_SHUFFLE(b,b,0xc9);
    xmm3=td_dot_product_lanes(XMM_SHUFFLE(a,a,0xd2),xmm2);
    xmm0=td_vec_SUB(td_dot_product_lanes(XMM_SHUFFLE(a,a,0xc9),xmm1),xmm3);
    XMM_STORE(eax,xmm0);
    esp=frame+8;
}

/* Invert a rigid affine frame. Preserve the sign of negative zero in
 * translation and the incoming matrix's fourth lanes. */
void sub_00040AE0(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,88);
    edx=MEM_READ32(frame+8);
    PUSH32(esp,esi);PUSH32(esp,edi);
    esi=edx;edi=esp+32;ecx=16;
    xr_recomp_rep_move(4);
    unsigned dst=MEM_READ32(frame+8),src=esp+32;
    for(unsigned j=0;j<3;j++){
        unsigned a=(j==0?1:0),b=(j==2?1:2);
        eax=MEM_READ32(src+16*a+4*j);
        ecx=MEM_READ32(src+16*b+4*j);
        MEM_WRITE32(dst+16*j+4*a,eax);
        MEM_WRITE32(dst+16*j+4*b,ecx);
    }
    RecompXmm pos=XMM_MEM(dst+48);
    xmm0=td_dot_product_lanes(XMM_SHUFFLE(pos,pos,0),XMM_MEM(dst));
    xmm1=td_dot_product_lanes(XMM_SHUFFLE(pos,pos,0x55),XMM_MEM(dst+16));
    xmm2=td_dot_product_lanes(XMM_SHUFFLE(pos,pos,0xaa),XMM_MEM(dst+32));
    xmm0=td_vec_ADD(td_vec_ADD(xmm0,xmm1),xmm2);
    XMM_STORE(dst+48,xmm0);
    eax=edx+48;
    MEM_WRITE32(esp+12,eax);MEM_WRITE32(esp+8,0x80000000u);
    RecompXmm sign=XMM_SCALAR(-0.f);
    xmm0=XMM_XOR(XMM_SHUFFLE(sign,sign,0),xmm0);
    XMM_STORE(esp+16,xmm0);
    POP32(esp,edi);XMM_STORE(eax,xmm0);POP32(esp,esi);
    esp=frame+12;
}

/* Copy the two live regions of a transform packet, skipping the padding. */
void sub_0003FE10(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,esi);PUSH32(esp,edi);
    for(unsigned j=0;j<256;j+=64){
        esi=edx+j;edi=eax+j;ecx=16;
        xr_recomp_rep_move(4);
    }
    for(unsigned j=256;j<280;j+=4){
        ecx=MEM_READ32(edx+j);
        MEM_WRITE32(eax+j,ecx);
    }
    for(unsigned j=288;j<368;j+=16){
        xmm0=XMM_MEM(edx+j);
        XMM_STORE(eax+j,xmm0);
    }
    edx=MEM_READ32(edx+368);
    POP32(esp,edi);MEM_WRITE32(eax+368,edx);POP32(esp,esi);
    esp+=4;
}

void sub_00013D10(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,104);
    PUSH32(esp,esi);PUSH32(esp,edi);
    RecompXmm scale=XMM_SCALAR(MEM_READF(0x3a34b8));
    RecompXmm q=td_dot_product_lanes(XMM_MEM(edx),XMM_SHUFFLE(scale,scale,0));
    XMM_STORE(esp+32,q);
    float x=q.f[0],y=q.f[1],z=q.f[2],w=q.f[3];
    float one=MEM_READF(0x3b168c),xx=x*x,yy=y*y,zz=z*z;
    float xy=y*x,xz=z*x,yz=z*y,wx=w*x,wy=w*y,wz=w*z;
    MEM_WRITEF(esp+20,wz);MEM_WRITEF(esp+24,xx);MEM_WRITEF(esp+28,wx);
    unsigned m=esp+48;
    /* Keep untouched padding and the fourth row as supplied on stack. */
    MEM_WRITEF(m,(one-yy)-zz);MEM_WRITEF(m+4,wz+xy);MEM_WRITEF(m+8,xz-wy);
    MEM_WRITEF(m+16,xy-wz);MEM_WRITEF(m+20,(one-xx)-zz);MEM_WRITEF(m+24,wx+yz);
    MEM_WRITEF(m+32,wy+xz);MEM_WRITEF(m+36,yz-wx);MEM_WRITEF(m+40,(one-xx)-yy);
    xmm0=XMM_SCALAR((one-xx)-yy);xmm1=XMM_SCALAR(yz-wx);
    xmm2=XMM_SCALAR(wy+xz);xmm3=XMM_SCALAR(xz);
    xmm4=XMM_SCALAR(yy);xmm5=XMM_SCALAR(wx);xmm6=XMM_SCALAR(wx+yz);
    xmm7=XMM_SCALAR(one-xx);
    ecx=16;esi=m;edi=eax;
    xr_recomp_rep_move(4);
    POP32(esp,edi);POP32(esp,esi);
    esp=frame+8;
}

void sub_00019FB0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,ecx);
    float magnitude=fabsf(xmm0.f[0]);
    g_fp_stack[(g_fp_top+7)&7]=(double)magnitude;
    MEM_WRITEF(esp,magnitude);
    xmm0=XMM_SCALAR(MEM_READF(0x384208));
    SET_LO8(eax,xmm0.f[0]>=magnitude);
    POP32(esp,ecx);
    esp+=4;
}

void sub_00048680(void){
    XR_RECOMP_CONTEXT();
    unsigned frame=td_simd_frame(_xr_cpu,32);
    double *angle=&g_fp_stack[(g_fp_top+7)&7];
    *angle=MEM_READF(frame+8);recomp_x87_fsin(angle,&g_fp_cc);
    MEM_WRITEF(esp+16,(float)*angle);
    *angle=MEM_READF(frame+8);recomp_x87_fcos(angle,&g_fp_cc);
    xmm0=XMM_SCALAR((float)*angle);
    MEM_WRITEF(esp+12,xmm0.f[0]);
    ecx=eax;
    MEM_WRITE32(ecx,MEM_READ32(esp+16));
    MEM_WRITEF(esp+20,xmm0.f[0]);
    for(unsigned i=4;i<=12;i+=4){
        edx=MEM_READ32(esp+16+i);MEM_WRITE32(ecx+i,edx);
    }
    esp=frame+8;
}

/* Strided array callback dispatcher. The object address advances only
 * after the callback and the guest retains ownership of each object. */
void sub_00011000(void){
    XR_RECOMP_CONTEXT();
    eax=MEM_READ32(esp+12)-1;
    if((int32_t)eax>=0){
        unsigned saved=g_seh_ebp;
        PUSH32(esp,ebx);ebx=MEM_READ32(esp+20);
        PUSH32(esp,saved);
        unsigned step=MEM_READ32(esp+16);
        PUSH32(esp,esi);esi=MEM_READ32(esp+16);
        PUSH32(esp,edi);
        edi=eax+1;
        do{
            ecx=esi;
            unsigned top=esp;
            PUSH32(esp,0x11024);
            RECOMP_ICALL_SAFE_AT(ebx,top,0x11022u);
            esi+=step;
        }while(--edi);
        POP32(esp,edi);POP32(esp,esi);POP32(esp,saved);POP32(esp,ebx);
    }
    esp+=20;
}
