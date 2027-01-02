#pragma once
// Guest memory remains little endian. Reuse a permission-checked stack
// mapping until the next callback. Crossing or unaligned accesses use the bus.
typedef struct { uint32_t base; uint8_t *ptr; } TdPage;

static inline TdPage td_page(CPUContext *cpu, uint32_t sp) {
    uint32_t base=sp & ~4095u;
    /* One coherent page-protection load for both rights. This helper
     * also backs the per-draw material and texture queues. */
    uint8_t *p=xr_vector_span(cpu,base,4096,XR_ACCESS_READ|XR_ACCESS_WRITE);
    return (TdPage){base,p};
}

static inline uint64_t td_read(CPUContext *cpu,TdPage page,uint32_t a,unsigned n) {
    uint32_t off=a-page.base;
    if (page.ptr && off<4096 && !(off&(n-1))) return xr_ram_scalar_read(page.ptr+off,n);
    return xr_recomp_fast_load_ctx(cpu,a,n);
}

static inline void td_write(CPUContext *cpu,TdPage page,uint32_t a,unsigned n,uint32_t value) {
    uint32_t off=a-page.base;
    if (page.ptr && off<4096 && !(off&(n-1))) xr_ram_scalar_write(page.ptr+off,n,value);
    else xr_recomp_fast_store_ctx(cpu,a,n,value);
}

// One local mapping per recurring audio stream. Resolve a fresh page
// on a boundary. Only the scalar helpers access memory, so unaligned,
// protected and MMIO accesses still follow the normal guest path.
static inline TdPage td_stream_page(CPUContext *cpu,TdPage *slot,uint32_t va) {
    if ((va & ~4095u) != slot->base)
        *slot=td_page(cpu,va);
    return *slot;
}
#define TD_STREAM_GET(p,a,n) td_read(_xr_cpu,td_stream_page(_xr_cpu,&(p),(a)),(a),n)
#define TD_STREAM_PUT(p,a,n,v) td_write(_xr_cpu,td_stream_page(_xr_cpu,&(p),(a)),(a),n,(v))
#define TD_STREAM_READ32(p,a) ((uint32_t)TD_STREAM_GET(p,a,4))
#define TD_STREAM_READ16(p,a) ((uint16_t)TD_STREAM_GET(p,a,2))
#define TD_STREAM_READS32(p,a) ((int32_t)TD_STREAM_READ32(p,a))
#define TD_STREAM_READS16(p,a) ((int16_t)TD_STREAM_READ16(p,a))
#define TD_STREAM_READF(p,a) ((union {uint32_t u;float f;}){.u=TD_STREAM_READ32(p,a)}.f)
#define TD_STREAM_WRITE32(p,a,v) TD_STREAM_PUT(p,a,4,(uint32_t)(v))
#define TD_STREAM_WRITES32 TD_STREAM_WRITE32
#define TD_STREAM_WRITE16(p,a,v) TD_STREAM_PUT(p,a,2,(uint16_t)(v))
#define TD_STREAM_WRITES16 TD_STREAM_WRITE16
#define TD_STREAM_WRITEF(p,a,v) TD_STREAM_WRITE32(p,a,((union {float f;uint32_t u;}){.f=(v)}.u))

#define TD_FRAME_READ32(a) ((uint32_t)td_read(_xr_cpu,page,a,4))
#define TD_FRAME_READ16(a) ((uint16_t)td_read(_xr_cpu,page,a,2))
#define TD_FRAME_READS32(a) ((int32_t)TD_FRAME_READ32(a))
#define TD_FRAME_READS16(a) ((int16_t)TD_FRAME_READ16(a))
#define TD_FRAME_WRITE32(a,v) td_write(_xr_cpu,page,a,4,(uint32_t)(v))
#define TD_FRAME_WRITES32 TD_FRAME_WRITE32
#define TD_FRAME_WRITE16(a,v) td_write(_xr_cpu,page,a,2,(uint16_t)(v))
#define TD_FRAME_READF(a) ((union {uint32_t u;float f;}){.u=TD_FRAME_READ32(a)}.f)
#define TD_FRAME_WRITEF(a,v) TD_FRAME_WRITE32(a,((union {float f;uint32_t u;}){.f=(v)}.u))
