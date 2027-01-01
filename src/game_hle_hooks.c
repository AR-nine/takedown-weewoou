#include "xr_game_hle.h"

#ifdef TD_HLE
#include <stdatomic.h>
#include <coreinit/time.h>
#include "xr_telemetry.h"
#ifdef TD_NATIVE_WMV
#include "wmv_native.h"
#include "xr_profile.h"
#include "xr_yuv420.h"
#endif
#define RECOMP_GENERATED_CODE
#define XR_RECOMP_CACHED_CONTEXT 1
#include "recomp_types.h"
#include "xr_mmx_pack.h"

/* The game writes its wide lens and aspect into the live camera.
 * Keep a single diagnostic sample of the exact guest float bits. */
bool hal_xr_widescreen(void) { return true; }
void td_projection(uint32_t aspect, uint32_t lens) {
    static atomic_bool seen;
    if (!atomic_exchange_explicit(&seen,true,memory_order_relaxed))
        xr_telemetry_note("telemetry=td_projection aspect=%08x lens=%08x wide=%u",
            aspect,lens,aspect==0x3fe38e39u && lens==0x3f99999au);
}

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

// The standard XMV matrix has integral Q15 coefficients. The largest
// unsaturated result is below 2^23. Only saturated blue can exceed
// 2^24, so integer MADs preserve the rounded byte exactly.
static inline uint32_t td_q15(int v) {
    return v<0 ? 0u : v>=255*32768 ? 255u : (unsigned)v>>15;
}

static void td_convert_420(const uint8_t *y,const uint8_t *u,const uint8_t *v,
                           unsigned yp,unsigned cp,uint8_t *out,unsigned dp) {
    for(unsigned row=0;row<8;row++){
        for(unsigned col=0;col<8;col++){
            int a=u[col]-128, b=v[col]-128;
            int blue=66126*a, green=-26640*b-12812*a, red=52298*b;
            for(unsigned j=0;j<2;j++){
                #pragma GCC unroll 2
                for(unsigned i=0;i<2;i++){
                    unsigned x=2*col+i;
                    int l=((int)y[j*yp+x]-16)*38139;
                    store32(out+j*dp+x*4,0xff000000u|td_q15(l+blue)|
                            td_q15(l+green)<<8|td_q15(l+red)<<16);
                }
            }
        }
        if(row!=7){y+=2*yp;u+=cp;v+=cp;out+=2*dp;}
    }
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
    if(mask==0xff000000u && bias==0xfff0u && cb==0xffffff80u && scale==38139u &&
       x[4].f[0]==66126.f && x[5].f[0]==-26640.f && x[6].f[0]==-12812.f &&
       x[7].f[0]==52298.f) {
        td_convert_420(y,u,v,yp,cp,dst,dp);
    } else for (unsigned row=0; row<8; ++row) {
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

#include "video_native.h"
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

/* Race update and collision bounds. The generator only selects arithmetic
 * with a broadcast operand. Keep each binary32 rounding point separate,
 * including the order of operands on the exceptional scalar path. */
enum TdPsOp { TD_PS_ADD, TD_PS_SUB, TD_PS_MUL, TD_PS_MUL_LEFT };

#ifdef ESPRESSO
/* Either signed zero or magnitude in [2^-60,2^60). Even a product or
 * cancellation of two adjacent inputs then cannot become subnormal.
 * Classify bits before touching an FPR to preserve signalling NaNs. */
static inline bool td_ps_lane(uint32_t bits) {
    uint32_t mag=bits<<1;
    return !mag || mag-(67u<<24)<(120u<<24);
}

static inline bool td_ps_vector(RecompXmm v) {
    return td_ps_lane(v.u[0]) && td_ps_lane(v.u[1]) &&
           td_ps_lane(v.u[2]) && td_ps_lane(v.u[3]);
}
#endif

static inline RecompXmm td_ps_sign(RecompXmm mask, RecompXmm v) {
#ifdef ESPRESSO
    /* 0017F7E0 broadcasts a writable stack word before every iteration. */
    if (__builtin_expect(mask.u[0]==0x80000000u && td_ps_vector(v),1)) {
        RecompXmm out;
#pragma GCC unroll 2
        for (unsigned i=0;i<4;i+=2) {
            float lo,hi;
            __asm__ (
                ".machine push\n\t.machine gekko\n\t"
                "ps_merge00 %0,%2,%3\n\t"
                "ps_neg %0,%0\n\t"
                "ps_merge11 %1,%0,%0\n\t.machine pop"
                : "=&f"(lo),"=&f"(hi) : "f"(v.f[i]),"f"(v.f[i+1]));
            out.f[i]=lo;
            out.f[i+1]=hi;
        }
        return out;
    }
#endif
    return XMM_XOR(mask,v);
}

static inline __attribute__((always_inline))
RecompXmm td_ps_op(enum TdPsOp op, RecompXmm a, RecompXmm b) {
#ifdef ESPRESSO
    RecompXmm v=op==TD_PS_MUL_LEFT?b:a;
    RecompXmm scale=op==TD_PS_MUL_LEFT?a:b;
    if (__builtin_expect(td_ps_lane(scale.u[0]) && td_ps_vector(v),1)) {
        RecompXmm out;
#pragma GCC unroll 2
        for (unsigned i=0;i<4;i+=2) {
            float lo,hi;
            /* Each pair lives inside a single asm block. Loads from the
             * reverse-storage register union still use guest lane order. */
#define TD_PS_BINARY(insn) __asm__ ( \
                ".machine push\n\t.machine gekko\n\t" \
                "ps_merge00 %0,%2,%3\n\t" insn "\n\t" \
                "ps_merge11 %1,%0,%0\n\t.machine pop" \
                : "=&f"(lo),"=&f"(hi) \
                : "f"(v.f[i]),"f"(v.f[i+1]),"f"(scale.f[0]))
            if (op==TD_PS_ADD)
                TD_PS_BINARY("ps_merge00 %1,%4,%4\n\tps_add %0,%0,%1");
            else if (op==TD_PS_SUB)
                TD_PS_BINARY("ps_merge00 %1,%4,%4\n\tps_sub %0,%0,%1");
            else
                TD_PS_BINARY("ps_muls0 %0,%0,%4");
#undef TD_PS_BINARY
            out.f[i]=lo;
            out.f[i+1]=hi;
        }
        return out;
    }
#endif
    if (op==TD_PS_ADD) return td_vec_ADD(a,b);
    if (op==TD_PS_SUB) return td_vec_SUB(a,b);
    return td_vec_MUL(a,b);
}

#define TD_VIDEO(id) void td_##id(CPUContext *); extern void td_original_##id(void);
#include "td_video.inc"
#undef TD_VIDEO

void td_002D0798(CPUContext *_xr_cpu) { TD_NEXT_BIT(); }

#ifdef TD_NATIVE_WMV
static bool td_movie(CPUContext *_xr_cpu,uint32_t state){
    XrMemory *mem=_xr_cpu->thread->memory;
    if(!xr_memory_access(mem,state,0x118,XR_ACCESS_READ))return false;
    unsigned cols=MEM_READ32(state+0xdc), rows=MEM_READ32(state+0xe0);
    if(!cols||cols>64||!rows||rows>48)return false;
    unsigned w=cols*16,h=rows*16;
    uint32_t src=MEM_READ32(state+8);
    if(src<4||!xr_memory_access(mem,src-4,4,XR_ACCESS_READ))return false;
    unsigned bytes=4*((MEM_READ32(src-4)&0x1ffff)+1);
    if(!xr_memory_access(mem,src,bytes,XR_ACCESS_READ))return false;
    const uint8_t *data=xr_ram_span(mem,src,bytes);
    if(!data)return false;
    unsigned config=(MEM_READ32(state+0xa8)&7u)<<7;
    for(unsigned i=0;i<6;i++)config|=(MEM_READ8(state+0xa0+i)&1u)<<(15-i);
    uint8_t *planes[3];
    for(unsigned i=0;i<3;i++){
        uint32_t addr=MEM_READ32(state+0xfc+4*i);
        unsigned n=(w*h)>>(i?2:0);
        if(!xr_memory_access(mem,addr,n,XR_ACCESS_WRITE))return false;
        planes[i]=xr_ram_span(mem,addr,n);
        if(!planes[i])return false;
    }
    OSTime start=OSGetSystemTime();
    bool decoded=td_decode_picture(state,w,h,config,data,bytes,planes);
    xr_profile_video_decode(OSGetSystemTime()-start);
    if(!decoded)return false;
    MEM_WRITE32(state+0x114,(data[3]&0x80)&&!MEM_READ32(state+0x114));
    return true;
}

#endif

// Preserve the guest stack and saved registers at codec boundaries.
// The first picture bit selects inter prediction or one of two intra paths.
void td_002CF71D(CPUContext *_xr_cpu) {
#ifdef TD_NATIVE_WMV
    // Never switch to another prediction history in the middle of a GOP.
    if(!td_movie(_xr_cpu,MEM_READ32(g_esp+4))){
        static unsigned failures;
        if(failures++<8)xr_telemetry_note("telemetry=wmv2_bad_picture");
    }
    g_esp+=8;
#else
    PUSH32(g_esp,g_esi);
    uint32_t stream=MEM_READ32(g_esp+8);
    g_esi=stream;
    PUSH32(g_esp,g_edi);
    g_ecx=stream;
    PUSH32(g_esp,0x002CF72Au);
    TD_NEXT_BIT();
    if(g_eax){
        PUSH32(g_esp,stream);
        PUSH32(g_esp,0x002CF774u);
        td_002CEC7A(_xr_cpu);
        g_eax=stream+0x114;
        g_ecx=MEM_READ32(g_eax)==0;
        MEM_WRITE32(g_eax,g_ecx);
    }else{
        MEM_WRITE32(stream+0x114,0);
        g_edx=7;g_ecx=stream;
        PUSH32(g_esp,0x002CF73Eu);
        td_002D084D(_xr_cpu);
        PUSH32(g_esp,5);
        PUSH32(g_esp,stream);
        PUSH32(g_esp,0x002CF746u);
        td_002D07E5(_xr_cpu);
        g_edi=g_eax;
        bool alternate=false;
        if(MEM_READ8(stream+0xa3)){
            g_ecx=stream;
            PUSH32(g_esp,0x002CF758u);
            TD_NEXT_BIT();
            alternate=g_eax!=0;
        }
        PUSH32(g_esp,g_edi);
        PUSH32(g_esp,stream);
        if(alternate){
            PUSH32(g_esp,0x002CF76Cu);
            td_002D43F6(_xr_cpu);
        }else{
            PUSH32(g_esp,0x002CF763u);
            td_002CE1A0(_xr_cpu);
        }
    }
    POP32(g_esp,g_edi);
    POP32(g_esp,g_esi);
    g_esp+=8;
#endif
}

#ifdef TD_NATIVE_WMV
/* Only the full, uncropped movie call in the verified scheduler. It
 * immediately returns after this call. Other sites keep the tile ABI. */

static unsigned td_full_movie(CPUContext *_xr_cpu,uint32_t dst){
    uint32_t sp=g_esp;
    if(MEM_READ32(sp)!=0x002cdd3f)return false;
    unsigned cols=MEM_READ32(sp+4),rows=MEM_READ32(sp+8);
    if(cols!=40||(rows!=22&&rows!=30))return false;
    unsigned w=cols*16,h=rows*16,dp=MEM_READ32(sp+36);
    if(MEM_READ32(sp+24)!=w||MEM_READ32(sp+28)!=h||dp<w*4||dp>8192)return false;
    XrMemory *mem=_xr_cpu->thread->memory;
    unsigned bytes=dp*(h-1)+w*4;
    if(!xr_memory_access(mem,dst,bytes,XR_ACCESS_WRITE))return false;
    uint8_t *out=xr_ram_span(mem,dst,bytes);
    if(!out)return false;
    const uint8_t *planes[3];
    for(unsigned i=0;i<3;i++){
        uint32_t addr=MEM_READ32(sp+12+i*4);
        unsigned size=(w*h)>>(i?2:0);
        if(!xr_memory_access(mem,addr,size,XR_ACCESS_READ))return false;
        planes[i]=xr_ram_span(mem,addr,size);
        if(!planes[i]||overlaps(out,bytes,planes[i],size))return false;
    }
    /* Keep the guest RGB surface authoritative. Always populate it
     * before returning, including when the display reuses this address. */
    bool parallel=td_movie_rgb(planes,w,h,out,dp);
    g_eax=16*dp-w*4;
    g_esp=sp+40;
    return parallel?3:1;
}
static void td_video_convert(CPUContext *_xr_cpu){
    uint32_t dst=MEM_READ32(g_esp+32);
    OSTime start=OSGetSystemTime();
    unsigned full=td_full_movie(_xr_cpu,dst);
    if(!full)td_002CDA91(_xr_cpu);
    xr_profile_video_convert(dst,OSGetSystemTime()-start);
    static unsigned reports;
    if(reports++<3)xr_telemetry_note("telemetry=xmv_output dst=%08x full=%u",dst,full);
}
#define TD_RUN_VIDEO(id) do { if(0x##id==0x002CDA91u)td_video_convert(_xr_cpu);else td_##id(_xr_cpu); } while(0)
#else
#define TD_RUN_VIDEO(id) td_##id(_xr_cpu)
#endif
#ifdef TD_VIDEO_CHECK
#include "video_check.h"
#define TD_VIDEO(id) void sub_##id(void) { XR_RECOMP_CONTEXT(); \
    if(0x##id==0x002CDA91u)td_frame_check(_xr_cpu); \
    if(td_reference())td_original_##id();else TD_RUN_VIDEO(id); }
#else
#define TD_VIDEO(id) void sub_##id(void) { XR_RECOMP_CONTEXT(); TD_RUN_VIDEO(id); }
#endif
#include "td_video.inc"
#undef TD_VIDEO

// Packed scratch vectors and strided particle inputs. Each lane is a
// little-endian guest word. Keep NaN payloads intact even for MOVAPS.
static inline RecompXmm td_vector_load(CPUContext *c,TdPage *cache,uint32_t va) {
    TdPage page=td_stream_page(c,cache,va);
    unsigned off=va-page.base;
    if (!page.ptr || (off&3u) || off>4096-16) return xr_xmm_load_ctx(c,va);
    RecompXmm v;
    for (unsigned i=0;i<4;i++) v.u[i]=load32(page.ptr+off+4*i);
    return v;
}
static inline void td_stack_store(CPUContext *c,TdPage *cache,uint32_t va,RecompXmm v) {
    TdPage page=td_stream_page(c,cache,va);
    unsigned off=va-page.base;
    if (!page.ptr || (off&3u) || off>4096-16) {
        xr_xmm_store_ctx(c,va,v);
        return;
    }
    for (unsigned i=0;i<4;i++) store32(page.ptr+off+4*i,v.u[i]);
}
#define TD_VECTOR_LOAD(cache,a) td_vector_load(_xr_cpu,&(cache),(a))
#define TD_STACK_LOAD(a) TD_VECTOR_LOAD(span_t_esp,a)
#define TD_STACK_STORE(a,v) td_stack_store(_xr_cpu,&span_t_esp,(a),(v))

// WMA synthesis rounds the staged float to a signed integer before
// clipping. Espresso can truncate to a word directly, avoiding a 64-bit
// conversion and floor for every channel. Keep x87 exceptional cases.
static inline int32_t td_pcm_round(double x, uint16_t cw) {
    if (!(x > -2147483647.0 && x < 2147483647.0))
        return (int32_t)recomp_fist(x,cw,32);
    int32_t i=(int32_t)x;
    unsigned mode=(cw>>10)&3;
    if (mode==3) return i;
    double delta=x-(double)i;
    if (mode==1) return i-(delta<0);
    if (mode==2) return i+(delta>0);
    double frac=__builtin_fabs(delta);
    if (frac>0.5 || (frac==0.5 && (i&1))) i+=delta<0?-1:1;
    return i;
}
/* Read-only spans in the collision point expander are referenced from
 * their first byte. xyz is only halfword-aligned on alternate points.
 * A null mapping makes td_read use the usual guest bus per access. */
static inline TdPage td_point_span(CPUContext *cpu,uint32_t base,unsigned size,unsigned alignment) {
    uint8_t *ptr=NULL;
    if(base>=4096 && (base&4095u)<=4096u-size)
        ptr=xr_ram_scalar_ptr(cpu->thread->memory,base,alignment,XR_ACCESS_READ);
    return (TdPage){base,ptr};
}

/* RecompXmm and guest RAM have identical little-endian object layouts.
 * The caller has validated the entire vector block on one page. */
static inline RecompXmm td_ram_corner(const uint8_t *base,unsigned index) {
    RecompXmm v;
    memcpy(&v,__builtin_assume_aligned(base+16*index,4),sizeof v);
    return v;
}

/* Classify a corner against two planes at once. Keep a pair inside
 * one asm block so GCC cannot spill the second lane as a scalar.
 * No PSQ state, reciprocal estimates or multiply-add contraction.
 * The final corner uses the reference helper to publish all scratch lanes. */
static inline __attribute__((always_inline))
unsigned td_corner_mask(const RecompXmm *planes, RecompXmm v) {
    RecompXmm distance;
#pragma GCC unroll 2
    for (unsigned i=0;i<4;i+=2) {
#ifdef ESPRESSO
        float lo,hi;
        __asm__ (
            ".machine push\n\t.machine gekko\n\t"
            "ps_merge00 %0,%5,%6\n\t"
            "ps_merge00 %1,%7,%8\n\t"
            "ps_muls0 %0,%0,%2\n\t"
            "ps_muls0 %1,%1,%3\n\t"
            "ps_add %0,%0,%1\n\t"
            "ps_merge00 %1,%9,%10\n\t"
            "ps_muls0 %1,%1,%4\n\t"
            "ps_add %0,%0,%1\n\t"
            "ps_merge00 %1,%11,%12\n\t"
            "ps_sub %0,%0,%1\n\t"
            "ps_merge11 %1,%0,%0\n\t.machine pop"
            : "=&f"(lo),"=&f"(hi)
            : "f"(v.f[0]),"f"(v.f[1]),"f"(v.f[2]),
              "f"(planes[0].f[i]),"f"(planes[0].f[i+1]),
              "f"(planes[1].f[i]),"f"(planes[1].f[i+1]),
              "f"(planes[2].f[i]),"f"(planes[2].f[i+1]),
              "f"(planes[3].f[i]),"f"(planes[3].f[i+1]));
        distance.f[i]=lo;
        distance.f[i+1]=hi;
#else
        for(unsigned j=i;j<i+2;j++)
            distance.f[j]=((v.f[0]*planes[0].f[j]+v.f[1]*planes[1].f[j])
                           +v.f[2]*planes[2].f[j])-planes[3].f[j];
#endif
    }
    return XMM_MOVEMASK(distance);
}

/* Two rows by two columns. Broadcast the left elements into a shared
 * right-column pair. Keep every multiply and add separately rounded,
 * in guest order. Four output registers also hold the temporary pair
 * and product until the final lane extraction. */
static inline void td_matrix_pair(RecompXmm *out,const float a[2][4],
                                  const float b[4][4]){
#pragma GCC unroll 2
    for(unsigned k=0;k<4;k+=2){
#ifdef ESPRESSO
        float x0,x1,y0,y1;
#define TD_ACCUM_PAIR(lo,hi,ax,ay) \
            "ps_merge00 %1," lo "," hi "\n\t" \
            "ps_muls0 %3,%1," ax "\n\t" \
            "ps_add %0,%0,%3\n\t" \
            "ps_muls0 %3,%1," ay "\n\t" \
            "ps_add %2,%2,%3\n\t"
        __asm__ (
            ".machine push\n\t.machine gekko\n\t"
            "ps_merge00 %1,%12,%13\n\t"
            "ps_muls0 %0,%1,%4\n\t"
            "ps_muls0 %2,%1,%8\n\t"
            TD_ACCUM_PAIR("%14","%15","%5","%9")
            TD_ACCUM_PAIR("%16","%17","%6","%10")
            TD_ACCUM_PAIR("%18","%19","%7","%11")
            "ps_merge11 %1,%0,%0\n\t"
            "ps_merge11 %3,%2,%2\n\t.machine pop"
            : "=&f"(x0),"=&f"(x1),"=&f"(y0),"=&f"(y1)
            : "f"(a[0][0]),"f"(a[0][1]),"f"(a[0][2]),"f"(a[0][3]),
              "f"(a[1][0]),"f"(a[1][1]),"f"(a[1][2]),"f"(a[1][3]),
              "f"(b[0][k]),"f"(b[0][k+1]),"f"(b[1][k]),"f"(b[1][k+1]),
              "f"(b[2][k]),"f"(b[2][k+1]),"f"(b[3][k]),"f"(b[3][k+1]));
#undef TD_ACCUM_PAIR
        out[0].f[k]=x0; out[0].f[k+1]=x1;
        out[1].f[k]=y0; out[1].f[k+1]=y1;
#else
        for(unsigned i=0;i<2;i++)for(unsigned j=k;j<k+2;j++)
            out[i].f[j]=((a[i][0]*b[0][j]+a[i][1]*b[1][j])+a[i][2]*b[2][j])+a[i][3]*b[3][j];
#endif
    }
}

/* The first pair of a triangle normal needs four independent products.
 * The tighter exponent range also leaves room for cancellation between
 * rounded products. Keep the W component's actual multiply/subtract for
 * non-finite inputs, even though it is normally zero. */
static inline RecompXmm td_face_cross(RecompXmm a, RecompXmm b) {
#ifdef ESPRESSO
    bool safe=true;
#pragma GCC unroll 3
    for(unsigned i=0;i<3;i++) {
        uint32_t x=a.u[i]<<1,y=b.u[i]<<1;
        safe &= (!x || x-(79u<<24)<(96u<<24)) &&
                (!y || y-(79u<<24)<(96u<<24));
    }
    if(__builtin_expect(safe,1)) {
        float lo,hi,tmp;
        __asm__ (
            ".machine push\n\t.machine gekko\n\t"
            "ps_merge00 %0,%4,%5\n\t"
            "ps_merge00 %2,%8,%6\n\t"
            "ps_mul %0,%0,%2\n\t"
            "ps_merge00 %1,%5,%3\n\t"
            "ps_merge00 %2,%7,%8\n\t"
            "ps_mul %1,%1,%2\n\t"
            "ps_sub %0,%0,%1\n\t"
            "ps_merge11 %1,%0,%0\n\t.machine pop"
            : "=&f"(lo),"=&f"(hi),"=&f"(tmp)
            : "f"(a.f[0]),"f"(a.f[1]),"f"(a.f[2]),
              "f"(b.f[0]),"f"(b.f[1]),"f"(b.f[2]));
        RecompXmm out;
        out.f[0]=lo; out.f[1]=hi;
        out.f[2]=a.f[0]*b.f[1]-a.f[1]*b.f[0];
        float w=a.f[3]*b.f[3];
        out.f[3]=w-w;
        return out;
    }
#endif
    return td_vec_SUB(td_vec_MUL(XMM_SHUFFLE(a,a,0xc9),XMM_SHUFFLE(b,b,0xd2)),
                      td_vec_MUL(XMM_SHUFFLE(a,a,0xd2),XMM_SHUFFLE(b,b,0xc9)));
}

/* A face uses two pairs of rows to transpose a composed 4x4 transform.
 * Keep unusual bit patterns on the integer path. Paired-single loads
 * would otherwise quiet NaNs or flush a denormal before the shuffle. */
static inline RecompXmm td_ps_interleave(unsigned first,RecompXmm a,RecompXmm b){
#ifdef ESPRESSO
    if(__builtin_expect(td_ps_vector(a)&&td_ps_vector(b),1)){
        RecompXmm result;
#pragma GCC unroll 2
        for(unsigned i=0;i<2;i++){
            float left,right;
            __asm__ (
                ".machine push\n\t.machine gekko\n\t"
                "ps_merge00 %0,%2,%3\n\t"
                "ps_merge11 %1,%0,%0\n\t.machine pop"
                : "=&f"(left),"=&f"(right)
                : "f"(a.f[first+i]),"f"(b.f[first+i]));
            result.f[2*i]=left;
            result.f[2*i+1]=right;
        }
        return result;
    }
#endif
    return first?XMM_UNPACK_HIGH(a,b):XMM_UNPACK_LOW(a,b);
}

/* Generated parents precede their inlined math helpers in VA order. */
static void fast_001CF153(void);
static void fast_001B23F0(void);
#include "native/td_particles.h"
#ifdef TD_RACE_CHECK
#define TD_MATH_CHILD(id) sub_##id()
#else
#define TD_MATH_CHILD(id) fast_##id()
#endif
#ifdef TD_NATIVE_FIXTURE
#include "td_fixtures.inc"
#else
#include "td_kernels.inc"
#undef TD_MATH_CHILD
// Separate an impact pause from a user pause. Publish no guest pointers.
#include <stdatomic.h>
static atomic_uint td_impacts, td_updates;
unsigned td_impact_count(void) { return atomic_load_explicit(&td_impacts,memory_order_relaxed); }
unsigned td_update_count(void) { return atomic_load_explicit(&td_updates,memory_order_relaxed); }
/* 00154A70 puts the radio into phase 9 for Impact Time. Resuming just
 * the hardware voice leaves the guest player paused (state 4). Its
 * update then skips the end-of-stream callback and playlist selection.
 * Expire only a sustained single-player impact hold after game updates
 * return. Keep the guest's own transition, track selection and I/O.
 * This function runs on the radio update thread, never the AX thread. */
typedef struct {
    uint64_t start;
    unsigned updates, advancing;
    bool released;
} TdHold;

static bool td_hold_expired(TdHold *h,uint64_t now,unsigned updates,
                            bool paused,bool impact) {
    if(h->released) return true;
    if(!h->start) {
        h->start=now;
        h->updates=updates;
        return false;
    }
    if(h->updates==updates) return false;
    h->updates=updates;
    if(++h->advancing>=3 && paused && impact && now-h->start>=3000)
        h->released=true;
    return h->released;
}

unsigned td_radio_hold(uint32_t radio,uint32_t player,uint32_t held) {
    XR_RECOMP_CONTEXT();
    static TdHold hold;
    if(!held || player!=0x73bacau || radio!=0x4115e8u ||
       MEM_READ32(0x73a1c0)!=1 || MEM_READ32(radio+0x5f8)!=5 ||
       !MEM_READ8(radio+0x538) || MEM_READ32(radio+0x554)>=44) {
        hold=(TdHold){0};
        return held;
    }
    if(hold.released) return 0;
    bool paused=MEM_READ32(radio+0x5f4)==9 && (MEM_READ32(radio+0x618)&0x80) &&
                MEM_READ32(radio+0x544)==4;
    if(!td_hold_expired(&hold,OSTicksToMilliseconds(OSGetSystemTime()),
                        td_update_count(),paused,td_impact_count()!=0)) return held;
    xr_telemetry_note("telemetry=td_radio_resume track=%u advancing=%u",MEM_READ32(radio+0x554),hold.advancing);
    return 0;
}

#ifdef TD_CHECK
static bool td_check_hold(void) {
    TdHold h={0};
    if(td_hold_expired(&h,100,10,true,true) ||
       td_hold_expired(&h,200,11,true,true) ||
       td_hold_expired(&h,300,12,true,true) ||
       td_hold_expired(&h,3099,13,true,true) ||
       td_hold_expired(&h,3100,13,true,true) ||
       td_hold_expired(&h,3101,14,true,false) ||
       td_hold_expired(&h,3102,15,false,true))return false;
    return td_hold_expired(&h,3103,16,true,true) &&
           td_hold_expired(&h,3104,16,false,false);
}
#endif

static inline void td_game_event(unsigned id) {
    if (id==0x00044170u) atomic_fetch_add_explicit(&td_impacts,1,memory_order_relaxed);
    if (id==0x00034130u) atomic_fetch_add_explicit(&td_updates,1,memory_order_relaxed);
}
#if defined(TD_CHECK) || defined(TD_RACE_CHECK)
#include "td_contract.h"
#else
#define TD_KERNEL(id) void sub_##id(void) { \
    td_game_event(0x##id); \
    fast_##id(); \
}
#endif
#include "td_hooks.inc"
#undef TD_KERNEL
#endif

bool game_hle_hooks(void) {
#ifdef TD_HLE
#ifdef TD_CHECK
    if(!td_check_hold()) return false;
    xr_telemetry_note("telemetry=td_hold_check pass=1");
#endif
    extern bool td_wma_register(void);
    if (!td_wma_register()) return false;
#define TD_VIDEO(id) if(!xr_register_hle_hook(0x##id,sub_##id))return false;
#include "td_video.inc"
#undef TD_VIDEO
#define TD_KERNEL(id) if (!xr_register_hle_hook(0x##id,sub_##id)) return false;
#include "td_hooks.inc"
#undef TD_KERNEL
    return xr_register_hle_hook(0x00307617u,sub_00307617) &&
           xr_register_hle_hook(0x002CD892u,sub_002CD892);
#else
    return true;
#endif
}
#endif /* !TD_NATIVE_FIXTURE */
