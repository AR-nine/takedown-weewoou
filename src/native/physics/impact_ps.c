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
        /* Two contiguous runs, keeping the same forward alias order. */
        for(unsigned pass=0;pass<2;pass++){
            unsigned pos=pass?body+0x70:basis;
            unsigned out=dst+0x30+pass*64;
            const uint8_t *from=xr_vector_span(_xr_cpu,pos,64,XR_ACCESS_READ);
            uint8_t *to=xr_vector_span(_xr_cpu,out,64,XR_ACCESS_WRITE);
            if(from&&to&&(uintptr_t)to-(uintptr_t)from>=64&&
               (uintptr_t)from-(uintptr_t)to>=64){
                memcpy(&xmm0,from+48,16);
                memcpy(to,from,64);
                continue;
            }
#pragma GCC unroll 4
            for(unsigned j=0;j<4;j++){
                xmm0=XMM_MEM(pos+j*16);
                XMM_STORE(out+j*16,xmm0);
            }
        }
    }
    PUSH32(esp,0x10aac7);
    TD_NATIVE_CALL(0010ABC0);
    POP32(esp,esi);
    esp=frame+8;
}

/* Contact-space matrix product used by the 10A490 impact response.
 * Evaluate all three rows before publishing any aliased output. */
void sub_00109040(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-56;
    ecx=MEM_READ32(frame+8);
    RecompXmm z=XMM_MEM(edx+32),y=XMM_MEM(edx+16),x=XMM_MEM(edx);
    PUSH32(esp,esi);
    edx=esp+8;
    for(unsigned row=0;row<3;row++){
        unsigned src=ecx+16*row;
        RecompXmm a0=XMM_SCALAR(MEM_READF(src));
        RecompXmm a1=XMM_SCALAR(MEM_READF(src+4));
        RecompXmm a2=XMM_SCALAR(MEM_READF(src+8));
        RecompXmm xx=XMM_SHUFFLE(a0,a0,0);
        RecompXmm yy=td_ps_op(TD_PS_MUL,y,XMM_SHUFFLE(a1,a1,0));
        RecompXmm zz=td_ps_op(TD_PS_MUL,z,XMM_SHUFFLE(a2,a2,0));
        RecompXmm result=td_vec_ADD(td_vec_ADD(td_ps_op(TD_PS_MUL,x,xx),yy),zz);
        XMM_STORE(esp+12+16*row,result);
        if(row==1){xmm4=zz;xmm5=yy;xmm6=xx;}
        if(row==2){
            MEM_WRITEF(edx,a0.f[0]);
            xmm0=zz;xmm1=yy;xmm2=result;xmm3=xx;
        }
    }
    PUSH32(esp,edi);
    edi=eax;esi=esp+16;ecx=12;
    xr_recomp_rep_move(4);
    POP32(esp,edi);POP32(esp,esi);
    esp=frame+12;
}

/* 110AF0 sorts eight-byte entries by the first float. The guest returns
 * +1 on both equal and unordered inputs, not the usual qsort zero. */
void sub_00110AD0(void){
    XR_RECOMP_CONTEXT();
    unsigned second=MEM_READ32(esp+8);
    ecx=MEM_READ32(esp+4);
    xmm0=XMM_SCALAR(MEM_READF(second));
    eax=xmm0.f[0]>MEM_READF(ecx)?UINT32_MAX:1;
    esp+=4;
}
