/* Dirty roots link at +8. Object links start at +0x90, children at +0x98
 * and siblings at +0x9c. The object callback can unlink or dirty a frame,
 * so read each successor after the callback. Keep guest stack scratch,
 * masks, return addresses and XMM outputs observable. */
#pragma once

static inline void td_frame_affine(CPUContext *_xr_cpu) {
    PUSH32(esp,ebx);
    ecx=MEM_READ32(esp+16);
    ebx=MEM_READ32(esp+12);
    eax=MEM_READ32(esp+8);
    RecompXmm source[4];
    const uint8_t *rows=xr_vector_span(_xr_cpu,ebx,64,XR_ACCESS_READ);
    if(rows)memcpy(source,rows,64);
    else for(unsigned i=0;i<4;i++)source[i]=XMM_MEM(ebx+i*16);
    RecompXmm a=source[0],b=source[1],c=source[2],d=source[3];
    RecompXmm ab=td_ps_interleave(0,a,b),cd=td_ps_interleave(0,c,d);
    xmm1=XMM_MOVE_LOW_TO_HIGH(td_ps_interleave(2,a,b),td_ps_interleave(2,c,d));
    xmm4=XMM_MOVE_LOW_TO_HIGH(ab,cd);
    xmm3=XMM_MOVE_HIGH_TO_LOW(cd,ab);
    /* Each parent row contributes a broadcast x/y/z component.
     * Do not contract the two adds into an FMA. */
    RecompXmm col[3];
    const uint8_t *span=xr_vector_span(_xr_cpu,ecx,48,XR_ACCESS_READ);
    RecompXmm row[3];
    if(span)memcpy(row,span,sizeof row);
#pragma GCC unroll 3
    for(unsigned j=0;j<3;j++){
        if(!span)for(unsigned k=0;k<3;k++)row[k]=XMM_MEM(ecx+16*k);
        RecompXmm l=td_ps_op(TD_PS_MUL_LEFT,XMM_SHUFFLE(row[0],row[0],j*85),xmm4);
        xmm6=td_ps_op(TD_PS_MUL_LEFT,XMM_SHUFFLE(row[1],row[1],j*85),xmm3);
        xmm7=td_ps_op(TD_PS_MUL_LEFT,XMM_SHUFFLE(row[2],row[2],j*85),xmm1);
        col[j]=td_vec_ADD(td_vec_ADD(l,xmm6),xmm7);
    }
    /* No writes occur between the paired matrix loads and the mask
     * reduction. Reuse their fourth lanes, including NaN payloads. */
    edx=rows?source[0].u[3]:MEM_READ32(ebx+12);
    edx&=span?row[0].u[3]:MEM_READ32(ecx+12);
    xmm0=td_ps_interleave(0,col[0],col[1]);
    xmm1=td_ps_interleave(2,col[0],col[1]);
    xmm5=col[2];
    XMM_STORE_LOW(eax,xmm0);
    MEM_WRITEF(eax+8,xmm5.f[0]);
    MEM_WRITE32(eax+12,edx);
    xmm0=XMM_SHUFFLE(xmm0,xmm5,0x1e);
    xmm2=XMM_MEM(ecx+48);
    XMM_STORE(eax+16,xmm0);
    xmm2=XMM_SHUFFLE(xmm2,xmm2,0xa4);
    XMM_STORE_LOW(eax+32,xmm1);
    XMM_STORE_HIGH(eax+40,xmm5);
    xmm1=td_vec_ADD(XMM_SHUFFLE(xmm1,xmm5,0x3e),xmm2);
    XMM_STORE(eax+48,xmm1);
    eax=MEM_READ32(esp+8);
    POP32(esp,ebx);
    esp+=4;
}

static inline void td_frame_notify(CPUContext *_xr_cpu,uint32_t link,uint32_t site) {
    eax=link-8;
    uint32_t saved=esp;
    PUSH32(esp,eax);
    uint32_t callback=MEM_READ32(eax+16);
    PUSH32(esp,site+3);
    RECOMP_ICALL_SAFE_AT(callback,saved,site);
}

static void td_frame_descend(CPUContext *_xr_cpu,bool notify) {
    PUSH32(esp,esi);
    esi=MEM_READ32(esp+8);
    if(esi){
        PUSH32(esp,ebx);
        uint32_t head=g_seh_ebp;
        if(notify)PUSH32(esp,head);
        PUSH32(esp,edi);
        if(!notify)edi=MEM_READ32(esp+20);
        do{
            ebx=MEM_READ8(esi+3);
            ebx|=notify?MEM_READ32(esp+24):edi;
            if(ebx&4){
                eax=MEM_READ32(esi+4)+0x50;
                PUSH32(esp,eax);
                ecx=esi+0x10;
                PUSH32(esp,ecx);
                edx=esi+0x50;
                PUSH32(esp,edx);
                PUSH32(esp,notify?0x001e1481u:0x001e165fu);
                td_frame_affine(_xr_cpu);
                esp+=12;
                if(!notify){
                    SET_LO8(eax,MEM_READ8(esi+3)&0xfbu);
                    MEM_WRITE8(esi+3,LO8(eax));
                }
            }
            if(notify){
                head=esi+0x90;
                edi=MEM_READ32(head);
                while(edi!=head){
                    td_frame_notify(_xr_cpu,edi,0x001e1498);
                    edi=MEM_READ32(edi);
                    esp+=4;
                }
                MEM_WRITE8(esi+3,MEM_READ8(esi+3)&0xf3u);
            }
            eax=MEM_READ32(esi+0x98);
            PUSH32(esp,ebx);
            PUSH32(esp,eax);
            PUSH32(esp,notify?0x001e14b5u:0x001e1677u);
            if(eax)td_frame_descend(_xr_cpu,notify);
            else{
                /* A null child only saves ESI and returns. Preserve the
                 * guest stack write without growing the host stack. */
                MEM_WRITE32(esp-4,esi);
                esp+=4;
            }
            esi=MEM_READ32(esi+0x9c);
            esp+=8;
        }while(esi);
        POP32(esp,edi);
        if(notify)POP32(esp,head);
        POP32(esp,ebx);
    }
    POP32(esp,esi);
    esp+=4;
}

static void td_frame_objects(CPUContext *_xr_cpu) {
    PUSH32(esp,g_ebp);
    uint32_t node=MEM_READ32(esp+8);
    if(node){
        PUSH32(esp,esi);
        PUSH32(esp,edi);
        do{
            edi=node+0x90;
            esi=MEM_READ32(edi);
            while(esi!=edi){
                td_frame_notify(_xr_cpu,esi,0x001e14f4);
                esi=MEM_READ32(esi);
                esp+=4;
            }
            MEM_WRITE8(node+3,MEM_READ8(node+3)&0xf7u);
            eax=MEM_READ32(node+0x98);
            PUSH32(esp,eax);
            PUSH32(esp,0x001e1510u);
            td_frame_objects(_xr_cpu);
            node=MEM_READ32(node+0x9c);
            esp+=4;
        }while(node);
        POP32(esp,edi);
        POP32(esp,esi);
    }
    POP32(esp,node);
    esp+=4;
}

static inline void td_frame_root(CPUContext *_xr_cpu,bool notify){
    PUSH32(esp,ebx);
    PUSH32(esp,g_seh_ebp);
    uint32_t root=MEM_READ32(esp+12);
    ebx=MEM_READ8(root+3);
    bool matrices=!notify||(ebx&1);
    if(notify||(ebx&4)){
        PUSH32(esp,esi);
        PUSH32(esp,edi);
        if(notify){
            MEM_WRITE32(esp+20,ebx);
            if(matrices)ebx&=4;
        }
        if(matrices&&(ebx&4)){
            esi=root+0x10;
            edi=root+0x50;
            ecx=16;
            xr_recomp_rep_move(4);
        }
        if(notify){
            edi=root+0x90;
            esi=MEM_READ32(edi);
            while(esi!=edi){
                td_frame_notify(_xr_cpu,esi,matrices?0x001e156b:0x001e15a9);
                esi=MEM_READ32(esi);
                esp+=4;
            }
        }else{
            POP32(esp,edi);
            POP32(esp,esi);
        }
    }
    if(matrices){
        eax=MEM_READ32(root+0x98);
        PUSH32(esp,ebx);
        PUSH32(esp,eax);
        PUSH32(esp,notify?0x001e1584u:0x001e16bdu);
        td_frame_descend(_xr_cpu,notify);
        esp+=8;
    }else{
        ecx=MEM_READ32(root+0x98);
        PUSH32(esp,ecx);
        PUSH32(esp,0x001e15c1u);
        td_frame_objects(_xr_cpu);
        esp+=4;
    }
    if(notify){
        SET_LO8(eax,MEM_READ8(esp+20)&0xf0u);
        POP32(esp,edi);
        POP32(esp,esi);
        MEM_WRITE8(root+3,LO8(eax));
    }else{
        MEM_WRITE8(root+3,ebx&0xfau);
    }
    POP32(esp,root);
    POP32(esp,ebx);
    esp+=4;
}

void sub_001E0650(void){ XR_RECOMP_CONTEXT(); td_frame_affine(_xr_cpu); }
void sub_001E1450(void){ XR_RECOMP_CONTEXT(); td_frame_descend(_xr_cpu,true); }
void sub_001E14D0(void){ XR_RECOMP_CONTEXT(); td_frame_objects(_xr_cpu); }
void sub_001E1530(void){ XR_RECOMP_CONTEXT(); td_frame_root(_xr_cpu,true); }
void sub_001E1630(void){ XR_RECOMP_CONTEXT(); td_frame_descend(_xr_cpu,false); }
void sub_001E1690(void){ XR_RECOMP_CONTEXT(); td_frame_root(_xr_cpu,false); }
void sub_001E15E0(void){
    XR_RECOMP_CONTEXT();
    enum { HEAD=0x75935c };
    PUSH32(esp,esi);
    esi=MEM_READ32(HEAD);
    while(esi!=HEAD){
        eax=esi-8;
        PUSH32(esp,eax);
        PUSH32(esp,0x001e15f9u);
        td_frame_root(_xr_cpu,true);
        esi=MEM_READ32(esi);
        esp+=4;
    }
    MEM_WRITE32(HEAD,HEAD);
    MEM_WRITE32(HEAD+4,HEAD);
    eax=1;
    POP32(esp,esi);
    esp+=4;
}
