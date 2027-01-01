/* Eight corners against four side planes, then two duplicated end
 * planes. This header is also instantiated with traceable loads. */
#ifdef TD_PLANES_RECORD
static void record_001B23F0(TdTape *tape) {
    tape->math_calls++;
#else
static void fast_001B23F0(void) {
#endif
    XR_RECOMP_CONTEXT();
    uint32_t frame=g_ebp;
    PUSH32(g_esp,frame);
    frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    PUSH32(g_esp,g_ebx);
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);
    const uint32_t desc=MEM_READ32(frame+8);
    TdPage coefficients={0}, points={0};
    RecompXmm planes[4];
    for(unsigned k=0;k<4;k++)
        planes[k]=TD_VECTOR_LOAD(coefficients,desc+32+16*k);

    bool clipped=false;
    for(unsigned pass=2;pass;--pass) {
        const uint32_t vertices=MEM_READ32(frame+12);
        unsigned any=0, all=15;
        const uint8_t *block=xr_vector_span(_xr_cpu,vertices,128,XR_ACCESS_READ);
        if (block) {
#ifdef TD_PLANES_RECORD
#define TD_CORNER(i) TD_GET(vertices+16*(i),RecompXmm,td_ram_corner(block,(i)))
#else
#define TD_CORNER(i) td_ram_corner(block,(i))
#endif
            unsigned k=0;
            for(;k<7;++k) {
                RecompXmm v=TD_CORNER(k);
                unsigned mask=td_corner_mask(planes,v);
                any|=mask;
                all&=mask;
                /* Once the union is full and clipping is certain, neither
                 * outcome can change. Corner 7 still publishes the XMMs. */
                if(any==15 && (clipped || all!=15)) break;
            }
#ifdef TD_PLANES_RECORD
            /* Replay consumes all reads even when their math was skipped. */
            for(++k;k<7;++k) (void)TD_CORNER(k);
#endif
            g_xmm0=TD_CORNER(7);
#undef TD_CORNER
        } else {
            /* Keep all accesses in order for MMIO and page boundaries. */
            for(unsigned k=0;k<7;k++) {
                RecompXmm v=TD_VECTOR_LOAD(points,vertices+16*k);
                unsigned mask=td_corner_mask(planes,v);
                any|=mask;
                all&=mask;
            }
            g_xmm0=TD_VECTOR_LOAD(points,vertices+112);
        }
        for(unsigned k=0;k<4;k++) _xr_cpu->xmm[k+4]=planes[k];
        unsigned last=xr_xmm_plane_mask(_xr_cpu->xmm);
        clipped|=(all&last)!=15;
        g_edx=any|last;
        if(g_edx!=15) {
            g_eax=0;
            g_ecx=(g_ecx&0xffff0000u)|(pass<<8);
            break;
        }
        if(pass==1) {
            g_eax=clipped?1:2;
            g_ecx=1;
            break;
        }
        RecompXmm a=TD_VECTOR_LOAD(coefficients,desc);
        RecompXmm b=TD_VECTOR_LOAD(coefficients,desc+16);
        for(unsigned k=0;k<4;k++) {
            planes[k].u[0]=planes[k].u[1]=a.u[k];
            planes[k].u[2]=planes[k].u[3]=b.u[k];
        }
    }
    POP32(g_esp,g_edi);
    POP32(g_esp,g_esi);
    POP32(g_esp,g_ebx);
    POP32(g_esp,frame);
    g_esp+=4;
}
