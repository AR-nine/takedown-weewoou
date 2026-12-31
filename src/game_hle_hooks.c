#include "xr_game_hle.h"

#ifdef TD_HLE
#ifdef TD_CHECK
#include <stdatomic.h>
#include "xr_telemetry.h"
#endif
#define RECOMP_GENERATED_CODE
#define XR_RECOMP_CACHED_CONTEXT 1
#include "recomp_types.h"
#include "xr_mmx_pack.h"

extern void td_original_00307617(void);
extern void td_original_002CD892(void);

static inline uint32_t load32(const uint8_t *p) {
    uint32_t word;
    memcpy(&word, p, 4);
    return __builtin_bswap32(word);
}

static inline void store32(uint8_t *p, uint32_t word) {
    word = __builtin_bswap32(word);
    memcpy(p, &word, 4);
}

static bool overlaps(const uint8_t *p, unsigned n, const uint8_t *q, unsigned m) {
    uintptr_t a = (uintptr_t)p, b = (uintptr_t)q;
    return a < b ? b - a < n : a - b < m;
}

#ifdef TD_CHECK
// Private differential builds only. All affected spans must be ordinary,
// non-overlapping guest RAM before running the reference on the same inputs.
typedef struct {
    uint32_t regs[9];
    RecompMmx m[8];
    RecompXmm x[8];
    uint8_t stack[16];
} Snapshot;

static void capture(CPUContext *_xr_cpu, Snapshot *out, uint8_t *save) {
    uint32_t regs[] = {g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp,g_seh_ebp};
    memcpy(out->regs, regs, sizeof regs);
    memcpy(out->m, _xr_cpu->mm, sizeof out->m);
    memcpy(out->x, _xr_cpu->xmm, sizeof out->x);
    memcpy(out->stack, save, 16);
}

static void rewind_call(CPUContext *_xr_cpu, Snapshot *in, uint8_t *save) {
    g_eax=in->regs[0]; g_ecx=in->regs[1]; g_edx=in->regs[2]; g_esp=in->regs[3];
    g_ebp=in->regs[7]; g_seh_ebp=in->regs[8];
    memcpy(_xr_cpu->mm, in->m, sizeof in->m);
    memcpy(_xr_cpu->xmm, in->x, sizeof in->x);
    memcpy(save, in->stack, 16);
}

static void report(unsigned va, unsigned n, Snapshot *a, Snapshot *b, int equal) {
    equal = equal && !memcmp(a->regs,b->regs,sizeof a->regs) &&
        !memcmp(a->stack,b->stack,16) && !memcmp(a->m,b->m,sizeof a->m) &&
        !memcmp(a->x,b->x,sizeof a->x);
    if (!equal || n==1 || n==256)
        xr_telemetry_note("telemetry=hle_check va=%08x sample=%u equal=%d",va,n,equal);
}
#endif

// The fast path never calls back into the guest. Refill at most four bytes
// and publish one reservoir update. A short packet needs the original callback.
void sub_00307617(void) {
    XR_RECOMP_CONTEXT();
    uint32_t sp = g_esp;
    uint8_t *save = xr_vector_span(_xr_cpu,sp-16,28,XR_ACCESS_WRITE);
    if (!save || !xr_vector_span(_xr_cpu,sp-16,28,XR_ACCESS_READ)) goto slow;
    uint32_t stream = load32(save+20), skip = load32(save+24);
    if (stream > UINT32_MAX-39) goto slow;
    uint8_t *state = xr_vector_span(_xr_cpu,stream+24,16,XR_ACCESS_READ);
    if (!state || overlaps(state,16,save,28) ||
        !xr_vector_span(_xr_cpu,stream+24,16,XR_ACCESS_WRITE)) goto slow;
    uint32_t bits = load32(state+12);
    unsigned count = bits > 24 ? 0 : (32 - bits) >> 3;
    uint32_t cursor = load32(state), left = load32(state+4);
    uint32_t reservoir = load32(state+8);
    if (count) {
        if ((int32_t)left < (int)count) goto slow;
        unsigned misalign = cursor & 3;
        const uint8_t *p = xr_vector_span(_xr_cpu,cursor-misalign,count+misalign,XR_ACCESS_READ);
        if (!p || overlaps(p+misalign,count,state,16) || overlaps(p+misalign,count,save,28))
            goto slow;
        for (unsigned i=0; i<count; ++i)
            reservoir = (reservoir << 8) | p[misalign+i];
        bits += count*8;
    }
#ifdef TD_CHECK
    static atomic_uint checks;
    unsigned sample = atomic_fetch_add(&checks,1)+1;
    Snapshot initial, native, reference;
    uint8_t original[16], result[16];
    if (sample <= 256) {
        capture(_xr_cpu,&initial,save);
        memcpy(original,state,16);
    }
#endif
    store32(save+12,g_ebp);
    store32(save+8,g_esi);
    if (count) {
        store32(save+4,g_ebx);
        store32(save,g_edi);
        g_edx = left-count;
        store32(state,cursor+count);
        store32(state+4,g_edx);
        store32(state+8,reservoir);
    }
    g_eax = skip > bits ? 0x80040004u : 0;
    g_ecx = skip > bits ? bits : bits-skip;
    if (count || skip <= bits) store32(state+12,g_ecx);
    // The generated epilogue pops into a local, leaving the published frame.
    g_ebp = g_seh_ebp = sp-4;
    g_esp = sp+12;
#ifdef TD_CHECK
    if (sample <= 256) {
        capture(_xr_cpu,&native,save);
        memcpy(result,state,16);
        rewind_call(_xr_cpu,&initial,save);
        memcpy(state,original,16);
        td_original_00307617();
        capture(_xr_cpu,&reference,save);
        report(0x00307617,sample,&native,&reference,!memcmp(result,state,16));
    }
#endif
    return;
slow:
    td_original_00307617();
}

// Require positive, disjoint rows in a contiguous RAM mapping. Check every
// touched page, including mirrors, before changing guest memory.
static uint8_t *plane(CPUContext *cpu, uint32_t addr, unsigned pitch,
                      unsigned width, unsigned rows, unsigned access) {
    if (pitch < width || pitch > 65536 || (pitch & 3)) return NULL;
    uint8_t *base = xr_vector_span(cpu,addr,width,access);
    if (!base) return NULL;
    for (unsigned i=1; i<rows; ++i)
        if ((uintptr_t)xr_vector_span(cpu,addr+i*pitch,width,access) !=
            (uintptr_t)base+i*pitch) return NULL;
    return base;
}

static inline uint32_t color(float luma, float blue, float gv, float gu,
                             float red, uint32_t mask) {
    return mask | xr_pack_q15(blue+luma) |
        (xr_pack_q15((luma+gv)+gu)<<8) | (xr_pack_q15(red+luma)<<16);
}

// 16x16 4:2:0 conversion. Preserve the guest's coefficient order, Q15
// rounding and low-word wrap. Reuse each chroma product for four pixels.
void sub_002CD892(void) {
    XR_RECOMP_CONTEXT();
    RecompMmx *m = _xr_cpu->mm;
    RecompXmm *x = _xr_cpu->xmm;
    if (m[4].q || m[5].ud[0]!=m[5].ud[1] || m[6].ud[0]!=m[6].ud[1] ||
        m[7].ud[0]!=m[7].ud[1] || m[7].uw[0]!=m[7].uw[1]) goto slow;
    for (unsigned i=4; i<8; ++i)
        for (unsigned j=1; j<4; ++j)
            if (!(x[i].f[j]==x[i].f[0]) || x[i].f[j]==0) goto slow;
    uint32_t sp = g_esp;
    uint8_t *save = xr_vector_span(_xr_cpu,sp-16,48,XR_ACCESS_READ);
    if (!save || !xr_vector_span(_xr_cpu,sp-16,48,XR_ACCESS_WRITE)) goto slow;
    const uint8_t *args = save+20;
    uint32_t yp=load32(args+12), cp=load32(args+16), dp=load32(args+24);
    uint32_t ua=load32(args+4), va=load32(args+8);
    const uint8_t *y=plane(_xr_cpu,load32(args),yp,16,16,XR_ACCESS_READ);
    const uint8_t *u=plane(_xr_cpu,ua,cp,8,8,XR_ACCESS_READ);
    const uint8_t *v=plane(_xr_cpu,va,cp,8,8,XR_ACCESS_READ);
    uint8_t *dst=plane(_xr_cpu,load32(args+20),dp,64,16,XR_ACCESS_WRITE);
    if (!y || !u || !v || !dst) goto slow;
    unsigned size=15*dp+64;
    if (overlaps(dst,size,y,15*yp+16) || overlaps(dst,size,u,7*cp+8) ||
        overlaps(dst,size,v,7*cp+8) || overlaps(save,48,dst,size) ||
        overlaps(save,48,y,15*yp+16) || overlaps(save,48,u,7*cp+8) ||
        overlaps(save,48,v,7*cp+8)) goto slow;
#ifdef TD_CHECK
    static atomic_uint checks;
    unsigned sample=atomic_fetch_add(&checks,1)+1;
    Snapshot initial, native, reference;
    uint8_t result[16][64];
    if (sample <= 256) capture(_xr_cpu,&initial,save);
#endif
    store32(save+12,g_ebp);
    store32(save+8,g_ebx);
    store32(save+4,g_esi);
    store32(save,g_edi);
    uint32_t mask=m[7].ud[0]<<20, bias=m[7].uw[0], cb=m[6].ud[0];
    uint32_t scale=(uint32_t)(m[5].w[0]+m[5].w[1]);
    for (unsigned row=0; row<8; ++row) {
        for (unsigned col=0; col<8; ++col) {
            float a=(float)(int32_t)(u[row*cp+col]+cb);
            float b=(float)(int32_t)(v[row*cp+col]+cb);
            float blue=a*x[4].f[0], gv=b*x[5].f[0];
            float gu=a*x[6].f[0], red=b*x[7].f[0];
            for (unsigned j=2*row; j<2*row+2; ++j) {
                for (unsigned k=2*col; k<2*col+2; ++k) {
                    float l=(float)(int32_t)((int16_t)(y[j*yp+k]+bias)*scale);
                    store32(dst+j*dp+k*4,color(l,blue,gv,gu,red,mask));
                }
            }
        }
    }
    // Reconstruct the final four SIMD lanes, including live scratch registers.
    for (unsigned i=0; i<2; ++i) {
        unsigned last=7*cp+6+i;
        m[3].ud[i]=v[last]+cb;
        x[1].f[2*i]=x[1].f[2*i+1]=(float)(int32_t)(u[last]+cb);
        x[2].f[2*i]=x[2].f[2*i+1]=(float)m[3].d[i];
    }
    m[0]=MMX_FROM32(load32(y+15*yp+12));
    xr_mmx_color4(m,x,1);
    g_ecx=ua+7*cp+4;
    g_edx=va+7*cp+4;
    g_eax=0;
    // The generated epilogue pops into a local, leaving the published frame.
    g_ebp = g_seh_ebp = sp-4;
    g_esp=sp+32;
#ifdef TD_CHECK
    if (sample <= 256) {
        capture(_xr_cpu,&native,save);
        for (unsigned i=0; i<16; ++i) memcpy(result[i],dst+i*dp,64);
        rewind_call(_xr_cpu,&initial,save);
        td_original_002CD892();
        capture(_xr_cpu,&reference,save);
        int equal=1;
        for (unsigned i=0; i<16; ++i) equal &= !memcmp(result[i],dst+i*dp,64);
        report(0x002cd892,sample,&native,&reference,equal);
    }
#endif
    return;
slow:
    td_original_002CD892();
}

// Guest memory remains little endian. Reuse a permission-checked stack
// mapping until the next callback. Crossing or unaligned accesses use the bus.
typedef struct { uint32_t base; uint8_t *ptr; } TdPage;

static inline TdPage td_page(CPUContext *cpu, uint32_t sp) {
    uint32_t base=sp & ~4095u;
    uint8_t *p=xr_vector_span(cpu,base,4096,XR_ACCESS_WRITE);
    if (p && !xr_vector_span(cpu,base,4096,XR_ACCESS_READ)) p=NULL;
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

// Generated privately from fingerprinted bodies. Register locals span
// arithmetic loops, with explicit publication at guest and REP boundaries.
// MSB-first bitstream. Leave ECX as the remaining count or the
// advanced input pointer, matching the two distinct return paths.
#define TD_NEXT_BIT() do { \
    const uint32_t stream=g_ecx; \
    uint32_t remaining=MEM_READ32(stream+4); \
    if (remaining) { \
        g_ecx=--remaining; \
        MEM_WRITE32(stream+4,remaining); \
        g_eax=(MEM_READ32(stream) >> (remaining&31)) & 1u; \
    } else { \
        uint32_t next=MEM_READ32(stream+8); \
        uint32_t data=MEM_READ32(next); \
        g_edx=data; g_ecx=next+4; \
        MEM_WRITE32(stream,data); \
        MEM_WRITE32(stream+8,next+4); \
        MEM_WRITE32(stream+4,31); \
        g_eax=data>>31; \
    } \
    g_esp+=4; \
} while (0)
// 000367C0 uses packed float arithmetic. Keep each guest rounding point
// (-ffp-contract=off) and inline the four scalar Espresso lanes.
#define TD_VEC(name,op) \
static inline __attribute__((always_inline)) RecompXmm td_vec_##name(RecompXmm a,RecompXmm b) { \
    RecompXmm out; \
    _Pragma("GCC unroll 4") \
    for (unsigned i=0;i<4;i++) out.f[i]=a.f[i] op b.f[i]; \
    return out; \
}
TD_VEC(MUL,*)
TD_VEC(ADD,+)
TD_VEC(SUB,-)
#undef TD_VEC
#include "td_kernels.inc"
#ifdef TD_CHECK
#include "td_contract.h"
#else
#define TD_KERNEL(id) void sub_##id(void) { fast_##id(); }
#endif
#include "td_hooks.inc"
#undef TD_KERNEL
#endif

bool game_hle_hooks(void) {
#ifdef TD_HLE
#define TD_KERNEL(id) if (!xr_register_hle_hook(0x##id,sub_##id)) return false;
#include "td_hooks.inc"
#undef TD_KERNEL
    return xr_register_hle_hook(0x00307617u,sub_00307617) &&
           xr_register_hle_hook(0x002CD892u,sub_002CD892);
#else
    return true;
#endif
}
