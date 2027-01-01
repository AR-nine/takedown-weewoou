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
    TdPage span_t_esp = {0}, points = {0};

    const float x = (float)MEM_READS8(desc+10);
    const float y = (float)MEM_READS8(desc+11);
    TD_STREAM_WRITEF(span_t_esp,base+16,x);
    const float z = (float)MEM_READS8(desc+12);
    const uint32_t xyz = MEM_READ32(desc+4) + 6*g_edx;
    TD_STREAM_WRITEF(span_t_esp,base+20,y);
    TD_STREAM_WRITEF(span_t_esp,base+24,z);
    float scale = MEM_READF(0x3A2808);
    RecompXmm origin = TD_STACK_LOAD(base+16);
    TD_STREAM_WRITEF(span_t_esp,base+8,scale);

    const float a = (float)TD_STREAM_READ16(points,xyz);
    scale = TD_STREAM_READF(span_t_esp,base+8);
    const float b = (float)TD_STREAM_READ16(points,xyz+2);
    const float c = (float)TD_STREAM_READ16(points,xyz+4);
    TD_STREAM_WRITEF(span_t_esp,base+16,a);
    TD_STREAM_WRITEF(span_t_esp,base+20,b);
    TD_STREAM_WRITEF(span_t_esp,base+24,c);
    float divisor = MEM_READF(0x3B1830);
    RecompXmm point = TD_STACK_LOAD(base+16);
    TD_STREAM_WRITEF(span_t_esp,base+12,divisor);
    float extent = MEM_READF(0x3B16CC);
    g_ecx = base+12;
    divisor = TD_STREAM_READF(span_t_esp,g_ecx);
    TD_STREAM_WRITEF(span_t_esp,base+8,extent);
    g_edx = base+8;
    extent = TD_STREAM_READF(span_t_esp,g_edx);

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
