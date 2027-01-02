/* The contact dispatcher uses the squared translation gap before
 * entering the detailed pair test. Preserve the unordered branch. */
TD_NATIVE_ENTRY(0010ABC0){
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-16;
    /* Contact transforms occupy a single pair record. Validate both
     * translations together before issuing the paired distance test. */
    const uint8_t *pair=xr_vector_span(_xr_cpu,eax+0x60,0x100,XR_ACCESS_READ);
    RecompXmm left,right;
    if(pair){
        memcpy(&left,pair,16);
        memcpy(&right,pair+0xf0,16);
    }else{
        right=XMM_MEM(eax+0x150);
        left=XMM_MEM(eax+0x60);
    }
    RecompXmm gap=td_vec_SUB(left,right);
    RecompXmm sq=td_dot_product_lanes(gap,gap);
    xmm1=XMM_SHUFFLE(sq,sq,0x39);
    xmm2=XMM_SHUFFLE(xmm1,xmm1,0x39);
    float dist=(sq.f[0]+sq.f[1])+sq.f[2];
    ecx=esp+12;MEM_WRITEF(ecx,dist);
    xmm0=XMM_SCALAR(MEM_READF(0x3b1d9c));
    if(xmm0.f[0]>dist){
        SET_LO8(eax,0);
    }else{
        PUSH32(esp,eax);PUSH32(esp,0x10ac13);
        RECOMP_ABI_CALL(0x0010AC20u,sub_0010AC20);
    }
    esp=frame+8;
}

/* Transpose the contact basis in place for 10A490. The three W lanes
 * and the fourth row belong to the caller. Preserve all scratch rows. */
void sub_00108F90(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-56;
    PUSH32(esp,esi);PUSH32(esp,edi);
    ecx=eax+16;edx=eax+32;
    RecompXmm x=XMM_MEM(eax),y=XMM_MEM(ecx),z=XMM_MEM(edx);
    XMM_STORE(esp+32,x);XMM_STORE(esp+48,y);XMM_STORE(esp+16,z);
    RecompXmm xy=td_ps_interleave(0,x,y);
    RecompXmm zz=td_ps_interleave(2,x,y);
    XMM_STORE_LOW(eax,xy);
    XMM_STORE_HIGH(ecx,xy);
    XMM_STORE_LOW(edx,zz);
    MEM_WRITEF(eax+8,z.f[0]);MEM_WRITEF(ecx+8,z.f[1]);
    xmm0=XMM_SCALAR(y.f[2]);
    esp=frame+8;
}

/* The sweep emits a canonical signed pair. Preserve the MMX high
 * dword, clobbered ECX and the scratch slot seen by the caller. */
static inline void td_endpoint(CPUContext *_xr_cpu,bool upper){
    PUSH32(esp,ecx);
    unsigned left=MEM_READ32(esp+8),right=MEM_READ32(esp+12);
    bool take_right=upper ? (int32_t)right>(int32_t)left : (int32_t)left>(int32_t)right;
    unsigned id=take_right?right:left;
    mm1=MMX_FROM32(take_right?right:0);
    mm0=MMX_FROM32(id);
    mm0.ud[1]=upper && (int32_t)right<0 ? 0 : right;
    MEM_WRITE32(esp,id);
    eax=ecx=id;
    esp+=8;
}
TD_NATIVE_ENTRY(00011510){td_endpoint(_xr_cpu,true);}
TD_NATIVE_ENTRY(000114E0){td_endpoint(_xr_cpu,false);}
