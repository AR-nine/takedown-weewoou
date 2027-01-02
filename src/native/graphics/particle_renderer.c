/* 00044170 writes all four groups into a single checked reservation.
 * The simulation emits only packed XYZ/color. Reuse the original group
 * header space as padding, keeping every subsequent DMA offset intact. */
uint8_t *td_points_begin(CPUContext *cpu,uint32_t cursor) {
    const uint8_t *global=xr_vector_span(cpu,0x35fb48,4,XR_ACCESS_READ);
    uint8_t *dev;
    return global?live_span(cpu,get32(global),cursor,0x1908*4,&dev):NULL;
}

uint32_t td_points_end(uint8_t *dst,uint32_t start,uint32_t past,unsigned runs) {
    if(!dst || runs>4 || past-start<12 || past-start>12+16*1600 ||
       (past-start-12)%16 || (!runs)!=(past-start==12))return start;
    if(!runs) {
        put32(dst,0x417fc);put32(dst+4,1);
        put32(dst+8,0x417fc);put32(dst+12,0);
        return start+16;
    }
    unsigned n=(past-start-12)/16,words=3+4*n+runs;
    unsigned meta=xr_mesh_meta(words,1,n);
    put32(dst,XR_NATIVE_INLINE_TAG);
    put32(dst+4,meta);
    put32(dst+8,4);
    /* The reserve includes at most four run separators. */
    #pragma GCC unroll 4
    for(unsigned k=0;k<runs;k++)put32(dst+12+16*n+4*k,0);
    put32(dst+4*words,~meta);
    return start+4*words+4;
}
