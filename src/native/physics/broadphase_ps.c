/* The contact dispatcher uses the squared translation gap before
 * entering the detailed pair test. Preserve the unordered branch. */
void sub_0010ABC0(void){
    XR_RECOMP_CONTEXT();
    PUSH32(esp,g_ebp);
    unsigned frame=esp;
    g_ebp=g_seh_ebp=frame;
    esp=(frame&~15u)-16;
    RecompXmm b=XMM_MEM(eax+0x150);
    RecompXmm gap=td_vec_SUB(XMM_MEM(eax+0x60),b);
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
