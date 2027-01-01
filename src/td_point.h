/* Expand the packed point of a collision mesh. EDX indexes little-endian
 * xyz triples, the signed cell origin lives in the mesh descriptor and
 * EAX receives a full vector. Preserve the fourth scratch lane, stores
 * and the two separate floating-point scales, including the exact divide. */
#ifdef TD_POINT_RECORD
static void record_001B0F00(TdTape *tape) {
#else
static void fast_001B0F00(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame = g_esp;
    g_seh_ebp = g_ebp = frame;
    g_esp = (frame & ~15u) - 0x1c;
    const uint32_t desc = MEM_READ32(frame+8);
    PUSH32(g_esp,g_esi);
    const uint32_t base = g_esp;
    /* Only constant offsets within these three spans are used here.
     * The aligned scratch frame keeps its writes, including scratch W. */
    TdPage page={base,xr_vector_span(_xr_cpu,base,32,XR_ACCESS_READ|XR_ACCESS_WRITE)};
    TdPage cell=td_point_span(_xr_cpu,desc+4,9,4);
#ifdef TD_POINT_RECORD
#define TD_PT_GET(span,off,n) TD_GET((span).base+(off),TD_TYPE_##n,td_read(_xr_cpu,span,read_va,n))
#define TD_PT_VECTOR() TD_GET(base+16,RecompXmm,page.ptr?td_ram_corner(page.ptr,1):xr_xmm_load_ctx(_xr_cpu,read_va))
#else
#define TD_PT_GET(span,off,n) td_read(_xr_cpu,span,(span).base+(off),n)
#define TD_PT_VECTOR() (page.ptr?td_ram_corner(page.ptr,1):xr_xmm_load_ctx(_xr_cpu,base+16))
#endif
    const float x = (float)(int8_t)TD_PT_GET(cell,6,1);
    const float y = (float)(int8_t)TD_PT_GET(cell,7,1);
    TD_FRAME_WRITEF(base+16,x);
    const float z = (float)(int8_t)TD_PT_GET(cell,8,1);
    const uint32_t xyz = TD_PT_GET(cell,0,4) + 6*g_edx;
    TD_FRAME_WRITEF(base+20,y);
    TD_FRAME_WRITEF(base+24,z);
    float scale = MEM_READF(0x3A2808);
    RecompXmm origin = TD_PT_VECTOR();
    TD_FRAME_WRITEF(base+8,scale);

    TdPage points=td_point_span(_xr_cpu,xyz,6,2);
    const float a = (float)(uint16_t)TD_PT_GET(points,0,2);
    scale = TD_FRAME_READF(base+8);
    const float b = (float)(uint16_t)TD_PT_GET(points,2,2);
    const float c = (float)(uint16_t)TD_PT_GET(points,4,2);
    TD_FRAME_WRITEF(base+16,a);
    TD_FRAME_WRITEF(base+20,b);
    TD_FRAME_WRITEF(base+24,c);
    float divisor = MEM_READF(0x3B1830);
    RecompXmm point = TD_PT_VECTOR();
    TD_FRAME_WRITEF(base+12,divisor);
    float extent = MEM_READF(0x3B16CC);
    g_ecx = base+12;
    divisor = TD_FRAME_READF(base+12);
    TD_FRAME_WRITEF(base+8,extent);
    g_edx = base+8;
    extent = TD_FRAME_READF(base+8);
#undef TD_PT_GET
#undef TD_PT_VECTOR

#pragma GCC unroll 4
    for (unsigned k=0; k<4; ++k) {
        origin.f[k] *= scale;
        point.f[k] = (point.f[k]/divisor)*extent + origin.f[k];
        g_xmm0.f[k] = extent;
        g_xmm2.f[k] = divisor;
    }
    g_xmm1 = origin;
    g_xmm3 = point;
    XMM_STORE(g_eax,point);
    POP32(g_esp,g_esi);
    g_esp = frame;
    POP32(g_esp,frame);
    g_esp += 8;
}
